#pragma once
// realtek_hid.h — RealTek HID I2C bridge protocol for Gigabyte AORUS FO32U2P.
//
// The FO32U2P uses a Realtek RTD2739 scaler exposing its I2C register bus
// through a USB HID bridge (0bda:1100). This is the NATIVE control path used
// by Gigabyte Control Center — more capable than DDC/CI for this monitor.
//
// Protocol reverse-engineered from RTKCmd_x64.dll / RtHIDlib.dll disassembly
// and kelvie/gbmonctl, then live-tested on the FO32U2P (2026-08-09).

#include <cstdint>
#include <optional>
#include <string>

#include <hidapi.h>

#include "vcp_codes.h"

namespace pacza {

// USB identifiers
inline constexpr uint16_t RTK_VID = 0x0BDA;
inline constexpr uint16_t RTK_PID = 0x1100;

// Report layout
inline constexpr int kReportId = 0x00;
inline constexpr int kPayloadSize = 192;
inline constexpr int kReportSize = 1 + kPayloadSize;

// Payload header
inline constexpr uint8_t kHdrMagic0 = 0x40;
inline constexpr uint8_t kHdrMagic1 = 0xC6;
inline constexpr uint8_t kHdrWrite = 0x20;
inline constexpr uint8_t kHdrRead = 0x24;
inline constexpr uint8_t kHdrReg = 0x6E;
inline constexpr uint8_t kHdrFlags = 0x80;
inline constexpr int kMsgOffset = 0x40;  // message starts at byte 64

// Message protocol
inline constexpr uint8_t kMsgMagic = 0x51;
inline constexpr uint8_t kMsgOpWrite = 0x03;
inline constexpr uint8_t kMsgOpRead = 0x01;
inline constexpr uint8_t kMsgLenBase = 0x81;  // + N payload bytes

// Property codes (verified against RTKCmd_x64.dll / DDC_CMD_x64.dll disassembly)
enum class RtkProp : uint16_t {
    // Display (2-byte props)
    RefreshOsd   = 0xE022,  // 0=off, 1=on ✅ (refresh rate / fps overlay)

    // Color
    ColorMode    = 0xE003,
    RedGain      = 0xE004,
    GreenGain    = 0xE005,
    BlueGain     = 0xE006,
    LowBlueLight = 0xE06E,  // 0-10

    // Gaming
    Crosshair      = 0xE037,  // 0=off, 1-4 ✅
    Overdrive      = 0xE06F,  // 0=off, 1=smart, 2=balanced, 3=picture, 4=speed ✅
    Freesync       = 0xE00C,  // 0/1 ✅
    AimStabilizer  = 0xE00A,  // 0/1 ✅
    Dashboard      = 0xE018,  // 0/1 ✅
    Counter        = 0xE028,  // 0=off, 1=on ✅

    // PIP/PBP
    PipMode = 0xE00E,  // 0=off, 1=PIP, 2=PBP ✅

    // Black Equalizer — 0xE002 per RTKCmd/DDC_CMD SetBlackEQ (was wrongly 0xE00D)
    BlackEqualizer = 0xE002,  // 0-15 (OSD menu range; ddcutil reports max 20)
    GamingTimer    = 0xE023,  // 0=off, 1=up, 2=down — NOT WORKING
    TimerSet       = 0xE026,
    TimerPause     = 0xE027,
    CounterValue   = 0xE02A,

    // PIP extras
    PipLocation = 0xE00F,
    PipSize     = 0xE010,

    // Input / KVM
    InputSource = 0xE02D,  // 0=HDMI1, 1=HDMI2, 2=DP, 3=Type-C
    KvmSwitch   = 0xE069,

    // Picture
    PictureMode   = 0xE02C,  // 0=Standard..8=Custom3
    ColorVibrance = 0xE00B,

    // OSD
    OsdTimeout = 0xE030,

    // Info (read-only)
    FwVersion = 0xE000,
    SocModel  = 0xE001,
};

// 1-byte VCP props (use write_1byte, NOT write_2byte!)
// Standard VCP codes come from vcp_codes.h (kVcpContrast, kVcpAudioVolume, ...).

class RealtekHid {
public:
    RealtekHid() = default;
    ~RealtekHid();

    RealtekHid(const RealtekHid&) = delete;
    RealtekHid& operator=(const RealtekHid&) = delete;

    // Open the device (auto-detects by VID:PID if no path given).
    // Returns false if the device is unavailable.
    bool open(const std::string& path = {});

    void close();
    bool is_open() const { return dev_ != nullptr; }
    const std::string& path() const { return path_; }

    // ── Low-level ──
    void set_property(RtkProp prop, uint8_t value);
    void write_1byte(uint8_t prop, uint8_t value);
    std::optional<int> get_property(RtkProp prop);  // experimental — may hang

    // ── Display ──
    void set_brightness(int value);          // 0-100 (1-byte VCP 0x10, per DLL)
    void set_contrast(int value);            // 0-100 (1-byte VCP 0x12)
    void set_refresh_osd(bool enabled);      // 0xE022
    void set_volume(int value);              // 0-100 (1-byte VCP 0x62, unconfirmed)

    // ── Gaming ──
    void set_crosshair(int mode);            // 0=off, 1-4
    void set_overdrive(int mode);            // 0-4
    void set_black_equalizer(int value);     // 0-15 (OSD menu range)
    void set_freesync(bool enabled);
    void set_aim_stabilizer(bool enabled);
    void set_gaming_timer(int mode);         // 0=off, 1=up, 2=down
    void set_timer_value(int minutes, int seconds);
    void set_timer_pause(bool paused);
    void set_counter(bool visible);
    void set_counter_value(int value);
    void set_dashboard(bool enabled);

    // ── PIP/PBP ──
    void set_pip_mode(int mode);             // 0=off, 1=PIP, 2=PBP
    void set_pip_location(int location);
    void set_pip_size(int size);

    // ── Color ──
    void set_color_mode(int mode);           // 0=Standard..8=Custom3
    void set_rgb_gains(int red, int green, int blue);
    void set_low_blue_light(int level);      // 0-10

    // ── Input / OSD ──
    void set_input_source(int source);       // 0=HDMI1, 1=HDMI2, 2=DP, 3=Type-C
    void set_kvm(int target);
    void set_osd_timeout(int seconds);

    // ── Info ──
    std::optional<int> get_firmware_version();

private:
    void send(const uint8_t* msg, size_t len, bool is_read);
    void send_report(const uint8_t* payload, size_t len);

    hid_device* dev_ = nullptr;
    std::string path_;
};

}  // namespace pacza
