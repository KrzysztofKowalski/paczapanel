#include "rgb_ite8595.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

#include "hid_util.h"

namespace pacza {

namespace {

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

// Speed tables (from RGB Fusion 2.0 protocol)
constexpr std::array<std::pair<uint8_t, uint8_t>, 6> kPulseSpeeds = {{
    {0x40, 0x06}, {0x78, 0x05}, {0xB0, 0x04}, {0xE8, 0x03}, {0x84, 0x03}, {0x20, 0x03},
}};
constexpr std::array<std::pair<uint8_t, uint8_t>, 6> kFlashSpeeds = {{
    {0x60, 0x09}, {0x90, 0x08}, {0xD0, 0x07}, {0x08, 0x07}, {0x40, 0x06}, {0x78, 0x05},
}};
constexpr std::array<std::array<uint8_t, 4>, 6> kCycleSpeeds = {{
    {0x78, 0x05, 0xB0, 0x04}, {0x7E, 0x04, 0x1A, 0x04}, {0x52, 0x03, 0xEE, 0x02},
    {0xF8, 0x02, 0x94, 0x02}, {0x26, 0x02, 0xC2, 0x01}, {0xCC, 0x01, 0x68, 0x01},
}};

}  // namespace

Ite8595Controller::~Ite8595Controller() {
    close();
}

bool Ite8595Controller::open_first() {
    if (dev_) return true;

    auto devices = find_all_hidraw(kIteVid, kItePid8595);
    if (devices.empty()) {
        // Also try the other ITE PIDs
        for (uint16_t pid : {kItePid8297, kItePid5702, kItePid5711}) {
            devices = find_all_hidraw(kIteVid, pid);
            if (!devices.empty()) break;
        }
    }
    if (devices.empty()) return false;

    path_ = devices.front();
    dev_ = hid_open_path(path_.c_str());
    return dev_ != nullptr;
}

void Ite8595Controller::close() {
    if (dev_) {
        hid_close(dev_);
        dev_ = nullptr;
    }
}

void Ite8595Controller::send_feature(const uint8_t* data, size_t len) {
    if (!dev_) throw std::runtime_error("ITE8595: device not open");
    std::array<uint8_t, kIteReportSize> buf{};
    std::memcpy(buf.data(), data, std::min(len, static_cast<size_t>(kIteReportSize)));
    int rv = hid_send_feature_report(dev_, buf.data(), kIteReportSize);
    if (rv < 0) {
        throw std::runtime_error(std::string("ITE8595: send_feature_report failed: ") + hid_error_string(dev_));
    }
}

std::vector<uint8_t> Ite8595Controller::get_feature() {
    std::array<uint8_t, kIteReportSize> buf{};
    buf[0] = kIteReportId;
    int rv = hid_get_feature_report(dev_, buf.data(), kIteReportSize);
    if (rv < 0) {
        throw std::runtime_error(std::string("ITE8595: get_feature_report failed: ") + hid_error_string(dev_));
    }
    return std::vector<uint8_t>(buf.begin(), buf.begin() + rv);
}

void Ite8595Controller::send_cmd(uint8_t cmd, uint8_t a, uint8_t b) {
    std::array<uint8_t, kIteReportSize> data{};
    data[0] = kIteReportId;
    data[1] = cmd;
    data[2] = a;
    data[3] = b;
    send_feature(data.data(), data.size());
}

IteDeviceInfo Ite8595Controller::get_device_info() {
    std::array<uint8_t, kIteReportSize> data{};
    data[0] = kIteReportId;
    data[1] = 0x60;
    send_feature(data.data(), data.size());

    // small delay for the device to respond
    auto resp = get_feature();

    IteDeviceInfo info;
    info.path = path_;
    info.vendor_id = kIteVid;
    info.product_id = kItePid8595;

    if (resp.size() >= 8) {
        uint32_t fw = static_cast<uint32_t>(resp[4]) | (static_cast<uint32_t>(resp[5]) << 8) |
                      (static_cast<uint32_t>(resp[6]) << 16) | (static_cast<uint32_t>(resp[7]) << 24);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", fw & 0xFF, (fw >> 8) & 0xFF,
                      (fw >> 16) & 0xFF, (fw >> 24) & 0xFF);
        info.firmware_version = buf;
    }
    if (resp.size() >= 60) {
        uint32_t chip = static_cast<uint32_t>(resp[56]) | (static_cast<uint32_t>(resp[57]) << 8) |
                        (static_cast<uint32_t>(resp[58]) << 16) | (static_cast<uint32_t>(resp[59]) << 24);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "0x%08X", chip);
        info.chip_id = buf;
    }
    uint8_t support_flags = resp.size() >= 11 ? resp[10] : 0;
    uint8_t strip_detect = resp.size() >= 4 ? resp[3] : 0;
    info.supports_gen2 = (support_flags & 0x01) != 0 && strip_detect == 0x01;
    info.supports_save = (support_flags & 0x01) != 0;

    // device name at bytes 12..40
    if (resp.size() >= 40) {
        std::string name(reinterpret_cast<const char*>(resp.data() + 12), 28);
        auto nul = name.find('\0');
        if (nul != std::string::npos) name.resize(nul);
        // trim
        auto not_space = [](unsigned char c) { return !std::isspace(c); };
        auto b = std::find_if(name.begin(), name.end(), not_space);
        auto e = std::find_if(name.rbegin(), name.rend(), not_space).base();
        name = (b < e) ? std::string(b, e) : "";
        info.device_name = name.empty() ? ("ITE (chip " + info.chip_id + ")") : name;
    }
    info.num_channels = 8;
    return info;
}

void Ite8595Controller::reset_controller() {
    for (uint8_t reg = 0x20; reg < 0x28; ++reg) {
        send_cmd(reg, 0x00, 0x00);
    }
    apply();
}

void Ite8595Controller::set_color(IteChannel channel, uint8_t r, uint8_t g, uint8_t b, int brightness) {
    // color_data = B G R 0x00 (little-endian BGR)
    std::array<uint8_t, 4> color_data = {b, g, r, 0x00};
    uint8_t br = static_cast<uint8_t>(std::clamp(brightness, 10, 100));

    auto channels = (channel == IteChannel::Sync)
                        ? std::vector<IteChannel>{IteChannel::Led1, IteChannel::Led2, IteChannel::Led3,
                                                  IteChannel::Led4, IteChannel::Led5, IteChannel::Led6,
                                                  IteChannel::Led7, IteChannel::Led8}
                        : std::vector<IteChannel>{channel};

    for (auto ch : channels) {
        std::array<uint8_t, kIteReportSize> data{};
        data[0] = kIteReportId;
        data[1] = 0x20 + static_cast<uint8_t>(ch);
        data[2] = 1 << static_cast<uint8_t>(ch);
        data[11] = 0x01;  // static mode
        data[12] = br;
        data[14] = color_data[0];
        data[15] = color_data[1];
        data[16] = color_data[2];
        data[17] = color_data[3];
        send_feature(data.data(), data.size());
    }
    apply();
}

void Ite8595Controller::set_effect(IteChannel channel, IteEffect effect,
                                   uint8_t r, uint8_t g, uint8_t b,
                                   IteSpeed speed, int brightness) {
    std::array<uint8_t, 4> color_bgr = {b, g, r, 0x00};
    uint8_t br = static_cast<uint8_t>(std::clamp(brightness, 10, 100));
    int si = static_cast<int>(speed);

    uint16_t p0, p1, p2;
    uint8_t pulses = 0, flash = 0, cycle = 0;

    switch (effect) {
        case IteEffect::Pulse: {
            p0 = static_cast<uint16_t>(kPulseSpeeds[si].first | (kPulseSpeeds[si].second << 8));
            p1 = p0;
            p2 = 200;
            break;
        }
        case IteEffect::Blinking:
        case IteEffect::DFlash: {
            p0 = 100;
            p1 = 100;
            p2 = static_cast<uint16_t>(kFlashSpeeds[si].first | (kFlashSpeeds[si].second << 8));
            pulses = (effect == IteEffect::Blinking) ? 1 : 0;
            flash = (effect == IteEffect::Blinking) ? 1 : 2;
            break;
        }
        case IteEffect::ColorCycle: {
            const auto& cs = kCycleSpeeds[si];
            p0 = static_cast<uint16_t>(cs[0] | (cs[1] << 8));
            p1 = static_cast<uint16_t>(cs[2] | (cs[3] << 8));
            p2 = 0;
            cycle = 7;
            break;
        }
        case IteEffect::Wave: {
            p0 = 1200;
            p1 = 100;
            p2 = 360;
            break;
        }
        default: {
            p0 = 1000;
            p1 = 1000;
            p2 = 200;
            break;
        }
    }

    auto channels = (channel == IteChannel::Sync)
                        ? std::vector<IteChannel>{IteChannel::Led1, IteChannel::Led2, IteChannel::Led3,
                                                  IteChannel::Led4, IteChannel::Led5, IteChannel::Led6,
                                                  IteChannel::Led7, IteChannel::Led8}
                        : std::vector<IteChannel>{channel};

    for (auto ch : channels) {
        std::array<uint8_t, kIteReportSize> data{};
        data[0] = kIteReportId;
        data[1] = 0x20 + static_cast<uint8_t>(ch);
        data[2] = 1 << static_cast<uint8_t>(ch);
        data[11] = static_cast<uint8_t>(effect);
        data[12] = br;
        data[14] = color_bgr[0];
        data[15] = color_bgr[1];
        data[16] = color_bgr[2];
        data[17] = color_bgr[3];
        // p0, p1, p2 as little-endian uint16 at bytes 18-23
        data[18] = p0 & 0xFF;
        data[19] = (p0 >> 8) & 0xFF;
        data[20] = p1 & 0xFF;
        data[21] = (p1 >> 8) & 0xFF;
        data[22] = p2 & 0xFF;
        data[23] = (p2 >> 8) & 0xFF;
        data[24] = cycle;
        data[25] = pulses;
        data[26] = flash;
        send_feature(data.data(), data.size());
    }
    apply();
}

void Ite8595Controller::turn_off() {
    for (uint8_t ch = 0; ch < 8; ++ch) {
        send_cmd(0x20 + ch, 0x00, 0x00);
    }
    apply();
}

void Ite8595Controller::apply() {
    send_cmd(0x28, 0xFF, 0x00);
}

}  // namespace pacza
