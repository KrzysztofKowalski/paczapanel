#include "cli.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <sys/types.h>
#include <unistd.h>

#include "hid_util.h"
#include "monitor_ddc.h"
#include "realtek_hid.h"
#include "rgb_ite8595.h"
#include "rgb_aura.h"

namespace pacza {

namespace {

// ── Small helpers ──

std::string to_lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string to_upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Parse an integer argument; throws std::invalid_argument on bad input.
int parse_int(const std::string& s, const char* what) {
    try {
        size_t pos = 0;
        int v = std::stoi(s, &pos);
        if (pos != s.size()) throw std::invalid_argument("trailing characters");
        return v;
    } catch (const std::exception&) {
        throw std::invalid_argument(std::string("Invalid ") + what + ": '" + s + "'");
    }
}

// Parse a bool-ish state argument (on/1/true/enable → true).
bool parse_state(const std::string& s) {
    std::string t = to_lower(s);
    return t == "on" || t == "1" || t == "true" || t == "enable";
}

// Parse RRGGBB hex color; throws std::invalid_argument on malformed input.
void parse_hex_color_or_throw(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
    if (!parse_hex_color(hex, r, g, b)) {
        throw std::invalid_argument("Invalid hex color: '" + hex + "'. Use RRGGBB format.");
    }
}

// Warn (like the Python logger.warning) if the current user lacks the
// groups needed for HID/DDC access.
void check_root() {
    if (geteuid() != 0) {
        int ngroups = getgroups(0, nullptr);
        if (ngroups < 0) return;
        std::vector<gid_t> groups(static_cast<size_t>(ngroups));
        if (ngroups > 0) getgroups(ngroups, groups.data());
        bool has_group = false;
        for (gid_t g : groups) {
            if (g == 44 || g == 46 || g == 114) {  // video, plugdev, i2c
                has_group = true;
                break;
            }
        }
        if (!has_group) {
            std::printf("WARNING: Missing plugdev/i2c group membership. HID/DDC access may fail.\n");
            std::printf("Run: sudo usermod -a -G plugdev,i2c $USER  (then re-login)\n");
            std::printf("\n");
        }
    }
}

// Try to open the RealTek HID device. Returns nullptr if unavailable
// (prints a warning to stderr, mirroring the Python logger.warning).
std::unique_ptr<RealtekHid> get_realtek() {
    auto dev = std::make_unique<RealtekHid>();
    if (dev->open()) return dev;
    std::fprintf(stderr, "WARNING: RealTek HID: could not open device\n");
    return nullptr;
}

// ── display command ──

struct DisplayArgs {
    int display_num = 1;
    std::string action;
    std::vector<std::string> rest;
};

DisplayArgs parse_display_args(const std::vector<std::string>& args) {
    DisplayArgs out;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--display") {
            if (i + 1 >= args.size()) throw std::invalid_argument("--display requires a value");
            out.display_num = parse_int(args[++i], "display number");
        } else if (a.rfind("--display=", 0) == 0) {
            out.display_num = parse_int(a.substr(10), "display number");
        } else if (out.action.empty()) {
            out.action = a;
        } else {
            out.rest.push_back(a);
        }
    }
    return out;
}

void require_args(const DisplayArgs& a, size_t n) {
    if (a.rest.size() < n) {
        throw std::invalid_argument("display " + a.action + " requires " + std::to_string(n) +
                                    " argument(s)");
    }
}

void require_n(const std::vector<std::string>& rest, size_t n, const char* what) {
    if (rest.size() < n) {
        throw std::invalid_argument(std::string(what) + " requires " + std::to_string(n) +
                                    " argument(s)");
    }
}

void cmd_display(const DisplayArgs& a) {
    const std::string& action = a.action;
    const int display = a.display_num;

    if (action == "info") {
        auto monitors = detect_monitors();
        if (monitors.empty()) {
            std::printf("No DDC/CI monitors detected.\n");
            return;
        }
        for (const auto& m : monitors) {
            std::printf("Display %d: %s\n", m.display_num, m.model.c_str());
            std::printf("  I2C bus:      %s\n", m.i2c_bus.c_str());
            std::printf("  Connector:    %s\n", m.drm_connector.c_str());
            std::printf("  MFG ID:       %s\n", m.mfg_id.c_str());
            std::printf("  Serial:       %s\n", m.serial_number.c_str());
            std::printf("  Product code: %d (0x%04X)\n", m.product_code, m.product_code);
            std::printf("  VCP version:  %s\n", m.vcp_version.c_str());

            try {
                auto state = get_monitor_state(m.display_num);
                std::printf("  Brightness:   %d\n", state.brightness);
                std::printf("  Contrast:     %d\n", state.contrast);
                std::printf("  Sharpness:    %d\n", state.sharpness);
                std::printf("  Color preset: %s\n", state.color_preset.c_str());
                std::printf("  RGB gains:    R=%d G=%d B=%d\n", state.red_gain, state.green_gain, state.blue_gain);
                std::printf("  Input source: %s\n", state.input_source.c_str());
                std::printf("  Audio volume: %d\n", state.audio_volume);
            } catch (const std::exception& e) {
                std::printf("  (Could not read state: %s)\n", e.what());
            }
            std::printf("\n");
        }
        return;
    }

    if (action == "brightness") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "brightness value");
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_brightness(value);
                rt->close();
                std::printf("Brightness set to %d\n", value);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID brightness failed: %s, trying DDC/CI...\n", e.what());
            }
        }
        set_brightness(value, display);
        std::printf("Brightness set to %d\n", value);
        return;
    }

    if (action == "contrast") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "contrast value");
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_contrast(value);
                rt->close();
                std::printf("Contrast set to %d\n", value);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID contrast failed: %s, trying DDC/CI...\n", e.what());
            }
        }
        set_contrast(value, display);
        std::printf("Contrast set to %d\n", value);
        return;
    }

    if (action == "sharpness") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "sharpness value");
        set_sharpness(value, display);
        std::printf("Sharpness set to %d\n", value);
        return;
    }

    if (action == "color") {
        require_args(a, 1);
        std::string preset = to_lower(a.rest[0]);
        static const std::vector<std::string> kPresets = {
            "srgb", "native", "5000k", "6500k", "7500k", "9300k", "user",
        };
        bool known = false;
        for (const auto& p : kPresets) {
            if (p == preset) { known = true; break; }
        }
        if (!known) {
            std::string avail;
            for (size_t i = 0; i < kPresets.size(); ++i) {
                if (i) avail += ", ";
                avail += kPresets[i];
            }
            throw std::invalid_argument("Unknown preset: " + preset + "\nAvailable: " + avail);
        }
        auto rt = get_realtek();
        if (rt) {
            try {
                static const std::vector<std::pair<std::string, int>> mode_map = {
                    {"srgb", 5}, {"native", 0}, {"5000k", 0}, {"6500k", 0},
                    {"7500k", 0}, {"9300k", 0}, {"user", 3},
                };
                int mode = 0;
                for (const auto& [name, m] : mode_map) {
                    if (name == preset) { mode = m; break; }
                }
                rt->set_color_mode(mode);
                rt->close();
                std::printf("Color preset set to %s\n", preset.c_str());
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID color failed: %s, trying DDC/CI...\n", e.what());
            }
        }
        set_color_preset(preset, display);
        std::printf("Color preset set to %s\n", preset.c_str());
        return;
    }

    if (action == "rgb-gains") {
        require_args(a, 3);
        int red = parse_int(a.rest[0], "red gain");
        int green = parse_int(a.rest[1], "green gain");
        int blue = parse_int(a.rest[2], "blue gain");
        set_rgb_gains(red, green, blue, display);
        std::printf("RGB gains set to R=%d G=%d B=%d\n", red, green, blue);
        return;
    }

    if (action == "input") {
        require_args(a, 1);
        std::string source = to_lower(a.rest[0]);
        static const std::vector<std::string> kSources = {"dp1", "dp2", "hdmi1"};
        bool known = false;
        for (const auto& s : kSources) {
            if (s == source) { known = true; break; }
        }
        if (!known) {
            throw std::invalid_argument("Unknown source: " + source);
        }
        set_input_source(source, display);
        std::printf("Input source set to %s\n", source.c_str());
        return;
    }

    if (action == "capabilities") {
        std::string caps = get_capabilities(display);
        std::printf("%s\n", caps.c_str());
        return;
    }

    if (action == "save") {
        save_settings(display);
        std::printf("Settings saved to monitor NVRAM.\n");
        return;
    }

    if (action == "gaming-info") {
        auto state = get_all_gaming_state(display);
        std::printf("Gaming features (Display %d):\n", display);
        std::printf("  Crosshair:       %d (0=off, 1-4=type)\n", state.crosshair);
        std::printf("  OverDrive:       %d (0=off, 1=smart, 2=balanced, 3=picture, 4=speed)\n", state.overdrive);
        std::printf("  Black Equalizer: %d\n", state.black_equalizer);
        std::printf("  FreeSync:        %s\n", state.freesync ? "ON" : "OFF");
        std::printf("  AIM Assist:      %s\n", state.aim_assist ? "ON" : "OFF");
        std::printf("  Gaming Timer:    %d\n", state.gaming_timer);
        std::printf("  Dashboard:       %s\n", state.dashboard ? "ON" : "OFF");
        std::printf("  PIP Mode:        %d (0=off, 1=PIP, 2=PBP)\n", state.pip_mode);
        std::printf("  Color Vibrance:  %d\n", state.color_vibrance);
        return;
    }

    if (action == "crosshair") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "crosshair value");
        if (value < 0 || value > 4) {
            throw std::invalid_argument("Crosshair value must be 0-4");
        }
        static const char* names[] = {"OFF", "Type 1", "Type 2", "Type 3", "Type 4"};
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_crosshair(value);
                rt->close();
                std::printf("Crosshair set to %s\n", names[value]);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID crosshair failed: %s\n", e.what());
            }
        }
        set_crosshair(value, display);
        std::printf("Crosshair set to %s\n", names[value]);
        return;
    }

    if (action == "overdrive") {
        require_args(a, 1);
        std::string mode = to_lower(a.rest[0]);
        static const std::vector<std::pair<std::string, int>> mapping = {
            {"off", 0}, {"smart", 1}, {"balanced", 2}, {"picture", 3}, {"speed", 4},
            {"0", 0}, {"1", 1}, {"2", 2}, {"3", 3}, {"4", 4},
        };
        int m = -1;
        for (const auto& [name, v] : mapping) {
            if (name == mode) { m = v; break; }
        }
        if (m < 0) {
            throw std::invalid_argument("Unknown mode: " + mode + ". Use: off, smart, balanced, picture, speed");
        }
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_overdrive(m);
                rt->close();
                std::printf("OverDrive set to %s\n", mode.c_str());
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID overdrive failed: %s\n", e.what());
            }
        }
        set_overdrive(m, display);
        std::printf("OverDrive set to %s\n", mode.c_str());
        return;
    }

    if (action == "black-equalizer") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "black equalizer value");
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_black_equalizer(value);
                rt->close();
                std::printf("Black equalizer set to %d\n", value);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID black equalizer failed: %s\n", e.what());
            }
        }
        set_black_equalizer(value, display);
        std::printf("Black equalizer set to %d\n", value);
        return;
    }

    if (action == "freesync") {
        require_args(a, 1);
        bool enabled = parse_state(a.rest[0]);
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_freesync(enabled);
                rt->close();
                std::printf("FreeSync %s\n", enabled ? "enabled" : "disabled");
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID freesync failed: %s\n", e.what());
            }
        }
        set_freesync(enabled, display);
        std::printf("FreeSync %s\n", enabled ? "enabled" : "disabled");
        return;
    }

    if (action == "aim") {
        require_args(a, 1);
        bool enabled = parse_state(a.rest[0]);
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_aim_stabilizer(enabled);
                rt->close();
                std::printf("AIM assist %s\n", enabled ? "enabled" : "disabled");
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID AIM failed: %s\n", e.what());
            }
        }
        set_aim_assist(enabled, display);
        std::printf("AIM assist %s\n", enabled ? "enabled" : "disabled");
        return;
    }

    if (action == "gaming-timer") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "gaming timer value");
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_gaming_timer(value);
                rt->close();
                std::printf("Gaming timer set to %d\n", value);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID gaming timer failed: %s\n", e.what());
            }
        }
        set_gaming_timer(value, display);
        std::printf("Gaming timer set to %d\n", value);
        return;
    }

    if (action == "dashboard") {
        require_args(a, 1);
        bool enabled = parse_state(a.rest[0]);
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_dashboard(enabled);
                rt->close();
                std::printf("Dashboard %s\n", enabled ? "enabled" : "disabled");
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID dashboard failed: %s\n", e.what());
            }
        }
        set_dashboard(enabled, display);
        std::printf("Dashboard %s\n", enabled ? "enabled" : "disabled");
        return;
    }

    if (action == "pip") {
        require_args(a, 1);
        std::string mode = to_lower(a.rest[0]);
        static const std::vector<std::pair<std::string, int>> mapping = {
            {"off", 0}, {"pip", 1}, {"pbp", 2}, {"0", 0}, {"1", 1}, {"2", 2},
        };
        int m = -1;
        for (const auto& [name, v] : mapping) {
            if (name == mode) { m = v; break; }
        }
        if (m < 0) {
            throw std::invalid_argument("Unknown mode: " + mode + ". Use: off, pip, pbp");
        }
        static const char* names[] = {"OFF", "PIP", "PBP"};
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_pip_mode(m);
                rt->close();
                std::printf("PIP/PBP set to %s\n", names[m]);
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID PIP failed: %s\n", e.what());
            }
        }
        set_pip_mode(m, display);
        std::printf("PIP/PBP set to %s\n", names[m]);
        return;
    }

    if (action == "color-vibrance") {
        require_args(a, 1);
        int value = parse_int(a.rest[0], "color vibrance value");
        set_color_vibrance(value, display);
        std::printf("Color vibrance set to %d\n", value);
        return;
    }

    if (action == "refresh-osd") {
        require_args(a, 1);
        bool enabled = parse_state(a.rest[0]);
        auto rt = get_realtek();
        if (rt) {
            try {
                rt->set_refresh_osd(enabled);
                rt->close();
                std::printf("Refresh OSD %s\n", enabled ? "ON" : "OFF");
                return;
            } catch (const std::exception& e) {
                rt->close();
                std::fprintf(stderr, "WARNING: RealTek HID refresh-osd failed: %s\n", e.what());
            }
        }
        throw std::runtime_error("Refresh OSD control requires RealTek HID device");
    }

    throw std::invalid_argument("Unknown display action: " + action);
}

// ── monitor-rgb command ──

void cmd_monitor_rgb(const std::vector<std::string>& args) {
    const std::string& action = args[0];
    std::vector<std::string> rest(args.begin() + 1, args.end());

    Ite8595Controller ctrl;
    if (!ctrl.open_first()) {
        throw std::runtime_error("No ITE 8595 RGB controller found. Is the monitor USB cable connected?");
    }

    try {
        if (action == "info") {
            auto info = ctrl.get_device_info();
            std::printf("ITE 8595 RGB Controller\n");
            std::printf("  Path:        %s\n", info.path.c_str());
            std::printf("  Firmware:    %s\n", info.firmware_version.c_str());
            std::printf("  Device name: %s\n", info.device_name.c_str());
            std::printf("  Chip ID:     %s\n", info.chip_id.c_str());
            std::printf("  Channels:    %d\n", info.num_channels);
            std::printf("  Gen2 ARGB:   %s\n", info.supports_gen2 ? "true" : "false");
            std::printf("  Save state:  %s\n", info.supports_save ? "true" : "false");
        } else if (action == "color") {
            require_n(rest, 1, "monitor-rgb color");
            uint8_t r, g, b;
            parse_hex_color_or_throw(rest[0], r, g, b);
            ctrl.set_color(IteChannel::Sync, r, g, b);
            std::printf("Monitor RGB set to #%s\n", to_upper(rest[0]).c_str());
        } else if (action == "pulse") {
            require_n(rest, 1, "monitor-rgb pulse");
            uint8_t r, g, b;
            parse_hex_color_or_throw(rest[0], r, g, b);
            ctrl.set_effect(IteChannel::Sync, IteEffect::Pulse, r, g, b);
            std::printf("Monitor RGB pulsing #%s\n", to_upper(rest[0]).c_str());
        } else if (action == "flash") {
            require_n(rest, 1, "monitor-rgb flash");
            uint8_t r, g, b;
            parse_hex_color_or_throw(rest[0], r, g, b);
            ctrl.set_effect(IteChannel::Sync, IteEffect::Blinking, r, g, b);
            std::printf("Monitor RGB flashing #%s\n", to_upper(rest[0]).c_str());
        } else if (action == "cycle") {
            ctrl.set_effect(IteChannel::Sync, IteEffect::ColorCycle, 255, 0, 0);
            std::printf("Monitor RGB color cycle\n");
        } else if (action == "wave") {
            ctrl.set_effect(IteChannel::Sync, IteEffect::Wave, 255, 0, 0);
            std::printf("Monitor RGB wave effect\n");
        } else if (action == "off") {
            ctrl.turn_off();
            std::printf("Monitor RGB turned off\n");
        } else {
            throw std::invalid_argument("Unknown monitor-rgb action: " + action);
        }
    } catch (...) {
        ctrl.close();
        throw;
    }
    ctrl.close();
}

// ── case-rgb command ──

void cmd_case_rgb(const std::vector<std::string>& args) {
    const std::string& action = args[0];
    std::vector<std::string> rest(args.begin() + 1, args.end());

    auto aura = AuraController::open_first();
    if (!aura) {
        throw std::runtime_error("No ASUS AURA controller found.");
    }

    // AuraController's destructor closes the device (RAII).
    if (action == "color") {
        require_n(rest, 1, "case-rgb color");
        uint8_t r, g, b;
        parse_hex_color_or_throw(rest[0], r, g, b);
        aura->set_static(r, g, b);
        std::printf("Case RGB set to #%s\n", to_upper(rest[0]).c_str());
    } else if (action == "breathing") {
        require_n(rest, 1, "case-rgb breathing");
        uint8_t r, g, b;
        parse_hex_color_or_throw(rest[0], r, g, b);
        aura->set_breathing(r, g, b);
        std::printf("Case RGB breathing #%s\n", to_upper(rest[0]).c_str());
    } else if (action == "cycle") {
        aura->set_color_cycle();
        std::printf("Case RGB color cycle\n");
    } else if (action == "off") {
        aura->turn_off();
        std::printf("Case RGB turned off\n");
    } else {
        throw std::invalid_argument("Unknown case-rgb action: " + action);
    }
}

// ── Usage text ──

void print_usage() {
    std::printf("paczapanel — Monitor & RGB control for Gigabyte Aorus hardware\n");
    std::printf("\n");
    std::printf("Usage:\n");
    std::printf("  paczapanel display [--display N] <action> [args...]\n");
    std::printf("  paczapanel monitor-rgb <action> [args...]\n");
    std::printf("  paczapanel case-rgb <action> [args...]\n");
    std::printf("  paczapanel --gui\n");
    std::printf("\n");
    std::printf("Commands:\n");
    std::printf("  display       Monitor OSD settings (DDC/CI + RealTek HID)\n");
    std::printf("  monitor-rgb   Monitor rear RGB LED (ITE 8595 / RGB Fusion 2.0)\n");
    std::printf("  case-rgb      Case/motherboard RGB (ASUS AURA)\n");
    std::printf("\n");
    std::printf("Run 'paczapanel <command>' with no action for command-specific help.\n");
}

void print_display_usage() {
    std::printf("usage: paczapanel display [--display N] <action> [args...]\n");
    std::printf("\n");
    std::printf("Actions:\n");
    std::printf("  info\n");
    std::printf("  brightness <0-100>\n");
    std::printf("  contrast <0-100>\n");
    std::printf("  sharpness <value>\n");
    std::printf("  color <srgb|native|5000k|6500k|7500k|9300k|user>\n");
    std::printf("  rgb-gains <R> <G> <B>\n");
    std::printf("  input <dp1|dp2|hdmi1>\n");
    std::printf("  capabilities\n");
    std::printf("  save\n");
    std::printf("  gaming-info\n");
    std::printf("  crosshair <0-4>\n");
    std::printf("  overdrive <off|smart|balanced|picture|speed|0-4>\n");
    std::printf("  black-equalizer <value>\n");
    std::printf("  freesync <on|off>\n");
    std::printf("  aim <on|off>\n");
    std::printf("  gaming-timer <value>\n");
    std::printf("  dashboard <on|off>\n");
    std::printf("  pip <off|pip|pbp|0-2>\n");
    std::printf("  color-vibrance <value>\n");
    std::printf("  refresh-osd <on|off>\n");
}

void print_monitor_rgb_usage() {
    std::printf("usage: paczapanel monitor-rgb <action> [args...]\n");
    std::printf("\n");
    std::printf("Actions:\n");
    std::printf("  info\n");
    std::printf("  color <RRGGBB>\n");
    std::printf("  pulse <RRGGBB>\n");
    std::printf("  flash <RRGGBB>\n");
    std::printf("  cycle\n");
    std::printf("  wave\n");
    std::printf("  off\n");
}

void print_case_rgb_usage() {
    std::printf("usage: paczapanel case-rgb <action> [args...]\n");
    std::printf("\n");
    std::printf("Actions:\n");
    std::printf("  color <RRGGBB>\n");
    std::printf("  breathing <RRGGBB>\n");
    std::printf("  cycle\n");
    std::printf("  off\n");
}

}  // namespace

int run_cli(int argc, char** argv) {
    check_root();

    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);

    if (args.empty()) {
        print_usage();
        return 1;
    }

    const std::string& command = args[0];
    std::vector<std::string> rest(args.begin() + 1, args.end());

    if (command == "display") {
        auto da = parse_display_args(rest);
        if (da.action.empty()) {
            print_display_usage();
            return 1;
        }
        cmd_display(da);
        return 0;
    }
    if (command == "monitor-rgb") {
        if (rest.empty()) {
            print_monitor_rgb_usage();
            return 1;
        }
        cmd_monitor_rgb(rest);
        return 0;
    }
    if (command == "case-rgb") {
        if (rest.empty()) {
            print_case_rgb_usage();
            return 1;
        }
        cmd_case_rgb(rest);
        return 0;
    }
    if (command == "--help" || command == "-h" || command == "help") {
        print_usage();
        return 0;
    }

    std::fprintf(stderr, "ERROR: Unknown command: %s\n", command.c_str());
    print_usage();
    return 1;
}

}  // namespace pacza
