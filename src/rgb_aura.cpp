#include "rgb_aura.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

#include "hid_util.h"

namespace pacza {

namespace {

// Compute the LED mask for color commands: bits [start, start+size) set.
// The mask is a 16-bit value (mask_hi/mask_lo in the report); bits beyond
// bit 15 are dropped, matching OpenRGB's unsigned short mask.
uint16_t get_mask(int start, int size) {
    if (start < 0 || size <= 0) {
        throw std::invalid_argument("AURA: invalid LED mask range");
    }
    uint32_t mask = 0;
    for (int i = 0; i < size; ++i) {
        int bit = start + i;
        if (bit >= 16) break;
        mask |= (1u << bit);
    }
    return static_cast<uint16_t>(mask);
}

// hidapi >= 0.13 returns wchar_t* from hid_error(); older versions return char*.
// Convert to std::string for exception messages.
std::string hid_error_string(hid_device* dev) {
#if HID_API_VERSION >= HID_API_MAKE_VERSION(0, 13, 0)
    const wchar_t* werr = hid_error(dev);
    if (!werr) return "";
    std::string out;
    for (const wchar_t* p = werr; *p != L'\0'; ++p) {
        out.push_back(static_cast<char>(*p & 0x7F));
    }
    return out;
#else
    const char* err = hid_error(dev);
    return err ? err : "";
#endif
}

}  // namespace

AuraController::~AuraController() {
    close();
}

bool AuraController::open(const std::string& path) {
    if (dev_) return true;

    if (path.empty()) {
        auto found = find_hidraw(kAuraVid, kAuraPid);
        if (!found) return false;
        path_ = *found;
    } else {
        path_ = path;
    }

    dev_ = hid_open_path(path_.c_str());
    if (!dev_) return false;

    try {
        // Init sequence matches OpenRGB's AuraUSBController:
        //   GetFirmwareVersion → GetConfigTable → SetGen1
        init_device();
    } catch (...) {
        hid_close(dev_);
        dev_ = nullptr;
        throw;
    }
    return true;
}

void AuraController::close() {
    if (dev_) {
        hid_close(dev_);
        dev_ = nullptr;
    }
}

void AuraController::write_report(const uint8_t* data, size_t len) {
    if (!dev_) throw std::runtime_error("AURA: device not open");

    std::array<uint8_t, kAuraReportSize> report{};
    std::memcpy(report.data(), data, std::min(len, static_cast<size_t>(kAuraReportSize)));

    int n = hid_write(dev_, report.data(), kAuraReportSize);
    if (n < 0) {
        throw std::runtime_error("AURA: hid_write failed: " + hid_error_string(dev_));
    }
}

std::vector<uint8_t> AuraController::read_report() {
    std::array<uint8_t, kAuraReportSize> resp{};
    int n = hid_read_timeout(dev_, resp.data(), kAuraReportSize, 500);
    if (n < 0) {
        throw std::runtime_error("AURA: hid_read failed: " + hid_error_string(dev_));
    }
    return std::vector<uint8_t>(resp.begin(), resp.begin() + static_cast<size_t>(n));
}

void AuraController::init_device() {
    // GetFirmwareVersion (0xEC 0x82) — part of OpenRGB's init; cache the
    // result so get_firmware_version() does not need a second round-trip.
    {
        std::array<uint8_t, kAuraReportSize> buf{};
        buf[0] = kAuraReportId;
        buf[1] = kAuraRequestFw;
        write_report(buf.data(), buf.size());
        auto resp = read_report();
        if (resp.size() >= 2 && resp[1] == 0x02) {
            size_t n = std::min<size_t>(16, resp.size() - 2);
            std::string ver(reinterpret_cast<const char*>(resp.data() + 2), n);
            auto nul = ver.find('\0');
            if (nul != std::string::npos) ver.resize(nul);
            fw_version_ = ver;
        }
    }

    // GetConfigTable (0xEC 0xB0) — determines the channel layout.
    read_config_table();

    // SetGen1 (0xEC 0x52 0x53 0x00 0x01) — required before LED control.
    send_set_gen1();
}

void AuraController::read_config_table() {
    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = kAuraRequestConfig;
    write_report(buf.data(), buf.size());

    auto resp = read_report();
    if (resp.size() < 64 || resp[1] != 0x30) {
        // Config table unavailable — fall back to a single FIXED channel.
        devices_.clear();
        return;
    }

    std::array<uint8_t, 60> config{};
    std::memcpy(config.data(), resp.data() + 4, 60);

    uint8_t num_total_mainboard_leds = config[0x1B];
    uint8_t num_rgb_headers = config[0x1D];
    uint8_t num_addressable_headers = config[0x02];

    if (num_total_mainboard_leds < num_rgb_headers) {
        num_rgb_headers = 0;
    }

    devices_.clear();
    uint8_t effect_channel = 0;

    // FIXED device: onboard LEDs + 4-pin RGB headers (channel 0).
    if (num_total_mainboard_leds > 0) {
        devices_.push_back({effect_channel, 0x04, num_total_mainboard_leds, num_rgb_headers, true});
        effect_channel++;
    }

    // ADDRESSABLE devices: one per ARGB header.
    for (int i = 0; i < num_addressable_headers; ++i) {
        devices_.push_back({effect_channel, static_cast<uint8_t>(i), 0x01, 0, false});
        effect_channel++;
    }
}

void AuraController::send_set_gen1() {
    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = 0x52;  // SetGen1 magic
    buf[2] = 0x53;  // SetGen1 magic
    buf[3] = 0x00;
    buf[4] = 0x01;
    write_report(buf.data(), buf.size());
}

std::string AuraController::get_firmware_version() {
    if (!dev_) return "unknown";
    if (!fw_version_.empty()) return fw_version_;

    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = kAuraRequestFw;
    try {
        write_report(buf.data(), buf.size());
        auto resp = read_report();
        if (resp.size() >= 2 && resp[1] == 0x02) {
            size_t n = std::min<size_t>(16, resp.size() - 2);
            std::string ver(reinterpret_cast<const char*>(resp.data() + 2), n);
            auto nul = ver.find('\0');
            if (nul != std::string::npos) ver.resize(nul);
            return ver;
        }
    } catch (const std::exception&) {
        // fall through to "unknown"
    }
    return "unknown";
}

void AuraController::send_effect(uint8_t channel, AuraMode mode) {
    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = kAuraModeEffect;
    buf[2] = channel;
    buf[3] = 0x00;  // reserved
    buf[4] = 0x00;  // shutdown flag
    buf[5] = static_cast<uint8_t>(mode);
    write_report(buf.data(), buf.size());
}

void AuraController::send_color(int start_led, int led_count, uint8_t r, uint8_t g, uint8_t b) {
    uint16_t mask = get_mask(start_led, led_count);
    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = kAuraModeEffectColor;
    buf[2] = static_cast<uint8_t>((mask >> 8) & 0xFF);
    buf[3] = static_cast<uint8_t>(mask & 0xFF);
    buf[4] = 0x00;  // shutdown flag

    int offset = 5 + 3 * start_led;
    for (int i = 0; i < led_count; ++i) {
        if (offset + i * 3 + 2 >= kAuraReportSize) break;
        buf[offset + i * 3 + 0] = r;
        buf[offset + i * 3 + 1] = g;
        buf[offset + i * 3 + 2] = b;
    }
    write_report(buf.data(), buf.size());
}

void AuraController::send_commit() {
    std::array<uint8_t, kAuraReportSize> buf{};
    buf[0] = kAuraReportId;
    buf[1] = kAuraModeCommit;
    buf[2] = 0x55;
    write_report(buf.data(), buf.size());
}

void AuraController::apply_effect(AuraMode mode, uint8_t r, uint8_t g, uint8_t b) {
    if (devices_.empty()) {
        // Fallback: single FIXED device on channel 0.
        send_effect(0, mode);
        send_color(0, num_leds_, r, g, b);
        send_commit();
        return;
    }

    // Apply the effect to every channel (FIXED + all ARGB headers), matching
    // OpenRGB's DeviceUpdateMode(). The color mask is cumulative across
    // channels: start_led = sum of num_leds of all previous channels.
    for (size_t ch = 0; ch < devices_.size(); ++ch) {
        const AuraDeviceInfo& dev = devices_[ch];
        send_effect(dev.effect_channel, mode);

        int start_led = 0;
        for (size_t i = 0; i < ch; ++i) {
            start_led += devices_[i].num_leds;
        }
        send_color(start_led, dev.num_leds, r, g, b);
    }
    send_commit();
}

void AuraController::set_static(uint8_t r, uint8_t g, uint8_t b) {
    apply_effect(AuraMode::Static, r, g, b);
}

void AuraController::set_color(uint8_t r, uint8_t g, uint8_t b) {
    apply_effect(AuraMode::Static, r, g, b);
}

void AuraController::set_breathing(uint8_t r, uint8_t g, uint8_t b) {
    apply_effect(AuraMode::Breathing, r, g, b);
}

void AuraController::set_flashing(uint8_t r, uint8_t g, uint8_t b) {
    apply_effect(AuraMode::Flashing, r, g, b);
}

void AuraController::set_color_cycle() {
    apply_effect(AuraMode::ColorCycle, 0xFF, 0x00, 0x00);
}

void AuraController::set_effect(AuraMode mode, uint8_t r, uint8_t g, uint8_t b) {
    apply_effect(mode, r, g, b);
}

void AuraController::turn_off() {
    apply_effect(AuraMode::Off, 0, 0, 0);
}

std::vector<std::string> AuraController::find_devices() {
    return find_all_hidraw(kAuraVid, kAuraPid);
}

std::unique_ptr<AuraController> AuraController::open_first() {
    auto devices = find_devices();
    if (devices.empty()) return nullptr;

    auto aura = std::make_unique<AuraController>();
    if (aura->open(devices.front())) {
        return aura;
    }
    return nullptr;
}

}  // namespace pacza
