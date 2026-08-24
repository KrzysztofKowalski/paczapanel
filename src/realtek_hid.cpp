#include "realtek_hid.h"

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

// XOR checksum of all bytes in the message.
uint8_t xor_checksum(const uint8_t* msg, size_t len) {
    uint8_t c = 0;
    for (size_t i = 0; i < len; ++i) c ^= msg[i];
    return c;
}

// Build a 2-byte property write message:
//   51 85 03 <prop_hi> <prop_lo> 00 <value> <checksum>
std::array<uint8_t, 8> msg_write_2byte(uint16_t prop, uint8_t value) {
    std::array<uint8_t, 8> m{};
    m[0] = kMsgMagic;
    m[1] = kMsgLenBase + 4;  // 0x85
    m[2] = kMsgOpWrite;
    m[3] = static_cast<uint8_t>(prop >> 8);
    m[4] = static_cast<uint8_t>(prop & 0xFF);
    m[5] = 0x00;  // value high
    m[6] = value;
    m[7] = xor_checksum(m.data(), 7);
    return m;
}

// Build a 1-byte VCP property write message:
//   51 84 03 <prop> 00 <value> <checksum>
std::array<uint8_t, 7> msg_write_1byte(uint8_t prop, uint8_t value) {
    std::array<uint8_t, 7> m{};
    m[0] = kMsgMagic;
    m[1] = kMsgLenBase + 3;  // 0x84
    m[2] = kMsgOpWrite;
    m[3] = prop;
    m[4] = 0x00;
    m[5] = value;
    m[6] = xor_checksum(m.data(), 6);
    return m;
}

// Build a read message:
//   51 83 01 <prop_hi> <prop_lo> <checksum>
std::array<uint8_t, 6> msg_read(uint16_t prop) {
    std::array<uint8_t, 6> m{};
    m[0] = kMsgMagic;
    m[1] = kMsgLenBase + 2;  // 0x83
    m[2] = kMsgOpRead;
    m[3] = static_cast<uint8_t>(prop >> 8);
    m[4] = static_cast<uint8_t>(prop & 0xFF);
    m[5] = xor_checksum(m.data(), 5);
    return m;
}

}  // namespace

RealtekHid::~RealtekHid() {
    close();
}

bool RealtekHid::open(const std::string& path) {
    if (dev_) return true;

    if (path.empty()) {
        auto found = find_hidraw(RTK_VID, RTK_PID);
        if (!found) return false;
        path_ = *found;
    } else {
        path_ = path;
    }

    dev_ = hid_open_path(path_.c_str());
    if (!dev_) return false;

    // hidapi on Linux (hidraw) does not need set_nonblocking for writes.
    return true;
}

void RealtekHid::close() {
    if (dev_) {
        hid_close(dev_);
        dev_ = nullptr;
    }
}

void RealtekHid::send_report(const uint8_t* payload, size_t len) {
    if (!dev_) throw std::runtime_error("RealtekHID: device not open");

    std::array<uint8_t, kReportSize> report{};
    report[0] = kReportId;
    std::memcpy(report.data() + 1, payload, std::min(len, static_cast<size_t>(kPayloadSize)));

    int n = hid_write(dev_, report.data(), kReportSize);
    if (n < 0) {
        throw std::runtime_error(std::string("RealtekHID: hid_write failed: ") +
                                 hid_error_string(dev_));
    }
}

void RealtekHid::send(const uint8_t* msg, size_t len, bool is_read) {
    std::array<uint8_t, kPayloadSize> payload{};
    payload[0] = kHdrMagic0;
    payload[1] = kHdrMagic1;
    payload[6] = is_read ? kHdrRead : kHdrWrite;
    payload[8] = kHdrReg;
    payload[10] = kHdrFlags;
    std::memcpy(payload.data() + kMsgOffset, msg, std::min(len, static_cast<size_t>(kPayloadSize - kMsgOffset)));
    send_report(payload.data(), payload.size());
}

void RealtekHid::set_property(RtkProp prop, uint8_t value) {
    auto m = msg_write_2byte(static_cast<uint16_t>(prop), value);
    send(m.data(), m.size(), false);
}

void RealtekHid::write_1byte(uint8_t prop, uint8_t value) {
    auto m = msg_write_1byte(prop, value);
    send(m.data(), m.size(), false);
}

std::optional<int> RealtekHid::get_property(RtkProp prop) {
    // Read protocol is experimental and may hang on FO32U2P.
    // Use DDC/CI (monitor_ddc) for reading current values.
    if (!dev_) return std::nullopt;

    auto m = msg_read(static_cast<uint16_t>(prop));
    send(m.data(), m.size(), true);

    // "00 packet" query (per gbmonctl/kelvie capture protocol)
    std::array<uint8_t, kPayloadSize> zp{};
    zp[0] = 0x40;
    zp[1] = 0xD6;
    zp[6] = kHdrRead;
    zp[8] = kHdrReg;
    zp[9] = 0x01;
    zp[10] = kHdrFlags;
    send_report(zp.data(), zp.size());

    std::array<uint8_t, kReportSize> resp{};
    int n = hid_read_timeout(dev_, resp.data(), kReportSize, 500);
    if (n < 10) return std::nullopt;

    // DLL convention: value at bytes 8-9 (BE uint16)
    return (resp[8] << 8) | resp[9];
}

// ── Display ──
// Brightness is a 1-byte VCP (0x10) per RTKCmd/DDC_CMD SetBrightness — NOT a
// 2-byte prop. 0xE002 is Black Equalizer, not brightness.
void RealtekHid::set_brightness(int value) {
    write_1byte(kVcpBrightness, static_cast<uint8_t>(std::clamp(value, 0, 100)));
}

void RealtekHid::set_contrast(int value) {
    write_1byte(kVcpContrast, static_cast<uint8_t>(std::clamp(value, 0, 100)));
}

void RealtekHid::set_refresh_osd(bool enabled) {
    set_property(RtkProp::RefreshOsd, enabled ? 1 : 0);
}

void RealtekHid::set_volume(int value) {
    write_1byte(kVcpAudioVolume, static_cast<uint8_t>(std::clamp(value, 0, 100)));
}

// ── Gaming ──
void RealtekHid::set_crosshair(int mode) {
    if (mode < 0 || mode > 4) throw std::invalid_argument("Crosshair 0-4");
    set_property(RtkProp::Crosshair, static_cast<uint8_t>(mode));
}

void RealtekHid::set_overdrive(int mode) {
    set_property(RtkProp::Overdrive, static_cast<uint8_t>(std::clamp(mode, 0, 4)));
}

void RealtekHid::set_black_equalizer(int value) {
    set_property(RtkProp::BlackEqualizer, static_cast<uint8_t>(value));
}

void RealtekHid::set_freesync(bool enabled) {
    set_property(RtkProp::Freesync, enabled ? 1 : 0);
}

void RealtekHid::set_aim_stabilizer(bool enabled) {
    set_property(RtkProp::AimStabilizer, enabled ? 1 : 0);
}

void RealtekHid::set_gaming_timer(int mode) {
    set_property(RtkProp::GamingTimer, static_cast<uint8_t>(std::clamp(mode, 0, 2)));
}

void RealtekHid::set_timer_value(int minutes, int seconds) {
    uint16_t val = static_cast<uint16_t>(((minutes % 100) << 8) | (seconds % 60));
    set_property(RtkProp::TimerSet, static_cast<uint8_t>(val & 0xFF));
}

void RealtekHid::set_timer_pause(bool paused) {
    set_property(RtkProp::TimerPause, paused ? 0 : 1);
}

void RealtekHid::set_counter(bool visible) {
    set_property(RtkProp::Counter, visible ? 1 : 0);
}

void RealtekHid::set_counter_value(int value) {
    set_property(RtkProp::CounterValue, static_cast<uint8_t>(value));
}

void RealtekHid::set_dashboard(bool enabled) {
    set_property(RtkProp::Dashboard, enabled ? 1 : 0);
}

// ── PIP/PBP ──
void RealtekHid::set_pip_mode(int mode) {
    set_property(RtkProp::PipMode, static_cast<uint8_t>(mode));
}

void RealtekHid::set_pip_location(int location) {
    set_property(RtkProp::PipLocation, static_cast<uint8_t>(location));
}

void RealtekHid::set_pip_size(int size) {
    set_property(RtkProp::PipSize, static_cast<uint8_t>(size));
}

// ── Color ──
void RealtekHid::set_color_mode(int mode) {
    set_property(RtkProp::ColorMode, static_cast<uint8_t>(mode));
}

void RealtekHid::set_rgb_gains(int red, int green, int blue) {
    set_property(RtkProp::RedGain, static_cast<uint8_t>(red));
    set_property(RtkProp::GreenGain, static_cast<uint8_t>(green));
    set_property(RtkProp::BlueGain, static_cast<uint8_t>(blue));
}

void RealtekHid::set_low_blue_light(int level) {
    set_property(RtkProp::LowBlueLight, static_cast<uint8_t>(std::clamp(level, 0, 10)));
}

// ── Input / OSD ──
void RealtekHid::set_input_source(int source) {
    set_property(RtkProp::InputSource, static_cast<uint8_t>(source));
}

void RealtekHid::set_kvm(int target) {
    set_property(RtkProp::KvmSwitch, static_cast<uint8_t>(target));
}

void RealtekHid::set_osd_timeout(int seconds) {
    set_property(RtkProp::OsdTimeout, static_cast<uint8_t>(seconds));
}

// ── Info ──
std::optional<int> RealtekHid::get_firmware_version() {
    return get_property(RtkProp::FwVersion);
}

}  // namespace pacza
