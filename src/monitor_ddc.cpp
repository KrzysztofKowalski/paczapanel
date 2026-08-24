#include "monitor_ddc.h"

#include <QProcess>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdio>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace pacza {

namespace {

// Format a VCP code as ddcutil expects: "0x87" (hex, lowercase).
std::string vcp_hex(uint8_t code) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", code);
    return buf;
}

// Extract "current value = X" from a ddcutil output line.
int extract_current_value(const std::string& line) {
    std::smatch m;
    if (std::regex_search(line, m, std::regex(R"(current value\s*=\s*(\d+))"))) {
        return std::stoi(m[1].str());
    }
    return 0;
}

// Extract "sl=0xNN" from a ddcutil output line.
int extract_sl_value(const std::string& line) {
    std::smatch m;
    if (std::regex_search(line, m, std::regex(R"(sl=0x([0-9a-fA-F]+))"))) {
        return std::stoi(m[1].str(), nullptr, 16);
    }
    return 0;
}

// Extract the value before "(" in a line like "  Select color preset: sRGB (sl=0x01)"
std::string extract_name(const std::string& line) {
    auto paren = line.find('(');
    auto colon = line.rfind(':');
    if (colon == std::string::npos) return "";
    std::string name = line.substr(colon + 1, paren == std::string::npos ? std::string::npos : paren - colon - 1);
    // trim
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    auto b = std::find_if(name.begin(), name.end(), not_space);
    auto e = std::find_if(name.rbegin(), name.rend(), not_space).base();
    return (b < e) ? std::string(b, e) : "";
}

void parse_vcp_line(const std::string& line, MonitorState& state) {
    if (line.find("Brightness") != std::string::npos && line.find("current value") != std::string::npos) {
        state.brightness = extract_current_value(line);
    } else if (line.find("Contrast") != std::string::npos && line.find("current value") != std::string::npos) {
        state.contrast = extract_current_value(line);
    } else if (line.find("Sharpness") != std::string::npos) {
        state.sharpness = extract_current_value(line);
    } else if (line.find("Select color preset") != std::string::npos) {
        state.color_preset = extract_name(line);
    } else if (line.find("Video gain: Red") != std::string::npos) {
        state.red_gain = extract_current_value(line);
    } else if (line.find("Video gain: Green") != std::string::npos) {
        state.green_gain = extract_current_value(line);
    } else if (line.find("Video gain: Blue") != std::string::npos) {
        state.blue_gain = extract_current_value(line);
    } else if (line.find("Input Source") != std::string::npos) {
        state.input_source = extract_name(line);
    } else if (line.find("Audio speaker volume") != std::string::npos) {
        state.audio_volume = extract_current_value(line);
    } else if (line.find("Power mode") != std::string::npos) {
        state.power_mode = extract_name(line);
    }
}

}  // namespace

std::string run_ddcutil(const std::vector<std::string>& args, int display) {
    QStringList qargs;
    if (display > 0) {
        qargs << "--display" << QString::number(display);
    }
    for (const auto& a : args) qargs << QString::fromStdString(a);

    QProcess proc;
    proc.start("ddcutil", qargs);
    if (!proc.waitForStarted(3000)) {
        throw std::runtime_error("ddcutil: could not start (is it installed?)");
    }
    if (!proc.waitForFinished(15000)) {
        proc.kill();
        throw std::runtime_error("ddcutil: timed out");
    }

    QByteArray out = proc.readAllStandardOutput();
    QByteArray err = proc.readAllStandardError();

    if (proc.exitCode() != 0) {
        std::string msg = "ddcutil exited with code " + std::to_string(proc.exitCode());
        if (!err.isEmpty()) msg += ": " + err.trimmed().toStdString();
        throw std::runtime_error(msg);
    }
    return out.toStdString();
}

std::vector<MonitorInfo> detect_monitors() {
    std::string output = run_ddcutil({"detect"});
    std::vector<MonitorInfo> monitors;
    std::istringstream ss(output);
    std::string line;
    MonitorInfo current;

    auto flush = [&]() {
        if (current.display_num > 0) {
            monitors.push_back(current);
            current = MonitorInfo{};
        }
    };

    while (std::getline(ss, line)) {
        // trim
        auto not_space = [](unsigned char c) { return !std::isspace(c); };
        auto b = std::find_if(line.begin(), line.end(), not_space);
        auto e = std::find_if(line.rbegin(), line.rend(), not_space).base();
        line = (b < e) ? std::string(b, e) : "";

        if (line.empty()) continue;

        if (line.rfind("Display ", 0) == 0 && line.find("I2C") == std::string::npos) {
            flush();
            std::istringstream ls(line);
            std::string word;
            ls >> word;  // "Display"
            int num = 0;
            ls >> num;
            current.display_num = num;
        } else if (line.find("I2C bus:") != std::string::npos) {
            current.i2c_bus = line.substr(line.find("I2C bus:") + 8);
        } else if (line.find("DRM connector:") != std::string::npos) {
            current.drm_connector = line.substr(line.find("DRM connector:") + 14);
        } else if (line.find("Mfg id:") != std::string::npos) {
            current.mfg_id = line.substr(line.find("Mfg id:") + 7);
        } else if (line.find("Model:") != std::string::npos) {
            current.model = line.substr(line.find("Model:") + 6);
        } else if (line.find("Product code:") != std::string::npos) {
            std::istringstream ps(line.substr(line.find("Product code:") + 13));
            ps >> current.product_code;
        } else if (line.find("Serial number:") != std::string::npos) {
            current.serial_number = line.substr(line.find("Serial number:") + 14);
        } else if (line.find("VCP version:") != std::string::npos) {
            current.vcp_version = line.substr(line.find("VCP version:") + 12);
        }
    }
    flush();
    return monitors;
}

MonitorState get_monitor_state(int display) {
    MonitorState state;

    // Query each VCP code individually. `getvcp all` is slow on this monitor
    // (~6s) and can be flaky, so we never use the bulk query.
    struct { uint8_t code; int MonitorState::*field; } vcp_map[] = {
        {kVcpBrightness, &MonitorState::brightness},
        {kVcpContrast, &MonitorState::contrast},
        {kVcpSharpness, &MonitorState::sharpness},
        {kVcpRedGain, &MonitorState::red_gain},
        {kVcpGreenGain, &MonitorState::green_gain},
        {kVcpBlueGain, &MonitorState::blue_gain},
        {kVcpAudioVolume, &MonitorState::audio_volume},
    };
    for (const auto& [code, field] : vcp_map) {
        try {
            std::string out = run_ddcutil({"getvcp", vcp_hex(code)}, display);
            std::istringstream ss(out);
            std::string line;
            while (std::getline(ss, line)) {
                parse_vcp_line(line, state);
            }
        } catch (const std::exception&) {
            // skip failed VCP
        }
    }

    // String-valued VCP codes (color preset, input source, power mode).
    for (uint8_t code : {kVcpColorPreset, kVcpInputSource, kVcpPowerMode}) {
        try {
            std::string out = run_ddcutil({"getvcp", vcp_hex(code)}, display);
            std::istringstream ss(out);
            std::string line;
            while (std::getline(ss, line)) {
                parse_vcp_line(line, state);
            }
        } catch (const std::exception&) {
            // skip failed VCP
        }
    }
    return state;
}

GamingState get_all_gaming_state(int display) {
    GamingState s;
    auto safe = [&](auto fn, auto& out) {
        try {
            out = fn();
        } catch (...) {
        }
    };
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpCrosshair)}, display)); }, s.crosshair);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpOverdrive)}, display)); }, s.overdrive);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpBlackEqualizer)}, display)); }, s.black_equalizer);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpFreesync)}, display)) != 0; }, s.freesync);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpAim)}, display)) != 0; }, s.aim_assist);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpGamingTimer)}, display)); }, s.gaming_timer);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpDashboard)}, display)) != 0; }, s.dashboard);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpPipMode)}, display)); }, s.pip_mode);
    safe([&] { return extract_sl_value(run_ddcutil({"getvcp", vcp_hex(kVcpColorVibrance)}, display)); }, s.color_vibrance);
    return s;
}

// ── Setters ──
void set_brightness(int value, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpBrightness), std::to_string(std::clamp(value, 0, 100))}, display);
}

void set_contrast(int value, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpContrast), std::to_string(std::clamp(value, 0, 100))}, display);
}

void set_sharpness(int value, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpSharpness), std::to_string(value)}, display);
}

void set_color_preset(const std::string& preset, int display) {
    struct { const char* name; int vcp; } map[] = {
        {"srgb", 0x01}, {"native", 0x02}, {"5000k", 0x04}, {"6500k", 0x05},
        {"7500k", 0x06}, {"9300k", 0x08}, {"user", 0x0B},
    };
    std::string p = preset;
    std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return std::tolower(c); });
    for (const auto& [name, vcp] : map) {
        if (p == name) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "0x%02X", vcp);
            run_ddcutil({"setvcp", vcp_hex(kVcpColorPreset), buf}, display);
            return;
        }
    }
    throw std::invalid_argument("Unknown color preset: " + preset);
}

void set_rgb_gains(int red, int green, int blue, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpRedGain), std::to_string(red)}, display);
    run_ddcutil({"setvcp", vcp_hex(kVcpGreenGain), std::to_string(green)}, display);
    run_ddcutil({"setvcp", vcp_hex(kVcpBlueGain), std::to_string(blue)}, display);
}

void set_input_source(const std::string& source, int display) {
    struct { const char* name; int vcp; } map[] = {
        {"dp1", 0x0F}, {"dp2", 0x10}, {"hdmi1", 0x11},
    };
    std::string s = source;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    for (const auto& [name, vcp] : map) {
        if (s == name) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "0x%02X", vcp);
            run_ddcutil({"setvcp", vcp_hex(kVcpInputSource), buf}, display);
            return;
        }
    }
    throw std::invalid_argument("Unknown input source: " + source);
}

void set_power_mode(bool on, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpPowerMode), on ? "0x01" : "0x04"}, display);
}

void save_settings(int display) {
    run_ddcutil({"setvcp", "0x02", "0x02"}, display);
}

std::string get_capabilities(int display) {
    return run_ddcutil({"capabilities"}, display);
}

// ── Gaming setters ──
void set_crosshair(int mode, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", mode);
    run_ddcutil({"setvcp", vcp_hex(kVcpCrosshair), buf}, display);
}

void set_overdrive(int mode, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", mode);
    run_ddcutil({"setvcp", vcp_hex(kVcpOverdrive), buf}, display);
}

void set_black_equalizer(int value, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", value);
    run_ddcutil({"setvcp", vcp_hex(kVcpBlackEqualizer), buf}, display);
}

void set_freesync(bool enabled, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpFreesync), enabled ? "0x01" : "0x00"}, display);
}

void set_aim_assist(bool enabled, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpAim), enabled ? "0x01" : "0x00"}, display);
}

void set_gaming_timer(int value, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", value);
    run_ddcutil({"setvcp", vcp_hex(kVcpGamingTimer), buf}, display);
}

void set_dashboard(bool enabled, int display) {
    run_ddcutil({"setvcp", vcp_hex(kVcpDashboard), enabled ? "0x01" : "0x00"}, display);
}

void set_pip_mode(int mode, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", mode);
    run_ddcutil({"setvcp", vcp_hex(kVcpPipMode), buf}, display);
}

void set_color_vibrance(int value, int display) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", value);
    run_ddcutil({"setvcp", vcp_hex(kVcpColorVibrance), buf}, display);
}

}  // namespace pacza
