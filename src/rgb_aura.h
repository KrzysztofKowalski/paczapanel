#pragma once
// rgb_aura.h — Motherboard RGB LED control via ASUS AURA LED Controller.
//
// The ASUS AURA LED Controller (0b05:19af) drives the RGB headers on ASUS
// motherboards. All communication uses HID output reports (hid_write), NOT
// feature reports — the HIDIOCSFEATURE ioctl does not work on this device.
//
// Protocol reverse-engineered from OpenRGB (AuraMainboardController).
// Tested working with: ASUS AURA LED Controller (0b05:19af).

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <hidapi.h>

namespace pacza {

// USB identifiers
inline constexpr uint16_t kAuraVid = 0x0B05;
inline constexpr uint16_t kAuraPid = 0x19AF;  // ASUS AURA LED Controller (motherboard 3)

// Report layout
inline constexpr uint8_t kAuraReportId = 0xEC;
inline constexpr int kAuraReportSize = 65;  // report_id + 64 bytes

// Protocol commands
inline constexpr uint8_t kAuraModeEffect = 0x35;       // set effect
inline constexpr uint8_t kAuraModeEffectColor = 0x36;  // set effect colors
inline constexpr uint8_t kAuraModeCommit = 0x3F;       // commit changes
inline constexpr uint8_t kAuraModeDirect = 0x40;       // direct mode (per-LED)
inline constexpr uint8_t kAuraRequestConfig = 0xB0;    // request config table
inline constexpr uint8_t kAuraRequestFw = 0x82;        // request firmware version

// Effect modes
enum class AuraMode : uint8_t {
    Off = 0,
    Static = 1,
    Breathing = 2,
    Flashing = 3,
    ColorCycle = 4,
    Rainbow = 5,
    Chase = 9,
    Wave = 11,
    Direct = 0xFF,
};

// One RGB channel/device, parsed from the device config table.
// Mirrors OpenRGB's AuraDeviceInfo.
struct AuraDeviceInfo {
    uint8_t effect_channel;  // channel used in the 0x35 effect command
    uint8_t direct_channel;  // channel used in the 0x40 direct command
    uint8_t num_leds;        // number of LEDs in effect mode
    uint8_t num_headers;     // number of 4-pin RGB headers (FIXED only)
    bool fixed;              // true = FIXED (onboard + 4-pin RGB headers),
                             // false = ADDRESSABLE (ARGB header)
};

class AuraController {
public:
    AuraController() = default;
    ~AuraController();

    AuraController(const AuraController&) = delete;
    AuraController& operator=(const AuraController&) = delete;

    // Open the device (auto-detects by VID:PID if no path given).
    // Returns false if the device is unavailable.
    bool open(const std::string& path = {});

    void close();
    bool is_open() const { return dev_ != nullptr; }
    const std::string& path() const { return path_; }

    // Number of LEDs on the addressable header (default 1).
    // Used as a fallback when the device config table cannot be read.
    void set_num_leds(int num_leds) { num_leds_ = num_leds; }
    int num_leds() const { return num_leds_; }

    // Channels parsed from the device config table (empty if the read failed).
    const std::vector<AuraDeviceInfo>& devices() const { return devices_; }

    // ── Info ──
    std::string get_firmware_version();

    // ── Effects ──
    void set_static(uint8_t r, uint8_t g, uint8_t b);
    void set_color(uint8_t r, uint8_t g, uint8_t b);  // alias for set_static
    void set_breathing(uint8_t r, uint8_t g, uint8_t b);
    void set_flashing(uint8_t r, uint8_t g, uint8_t b);
    void set_color_cycle();
    void set_effect(AuraMode mode, uint8_t r, uint8_t g, uint8_t b);
    void turn_off();

    // ── Discovery ──
    static std::vector<std::string> find_devices();
    static std::unique_ptr<AuraController> open_first();

private:
    void write_report(const uint8_t* data, size_t len);
    std::vector<uint8_t> read_report();
    void init_device();
    void read_config_table();
    void send_set_gen1();
    void send_effect(uint8_t channel, AuraMode mode);
    void send_color(int start_led, int led_count, uint8_t r, uint8_t g, uint8_t b);
    void send_commit();
    void apply_effect(AuraMode mode, uint8_t r, uint8_t g, uint8_t b);

    hid_device* dev_ = nullptr;
    std::string path_;
    std::string fw_version_;
    int num_leds_ = 1;
    std::vector<AuraDeviceInfo> devices_;
};

}  // namespace pacza
