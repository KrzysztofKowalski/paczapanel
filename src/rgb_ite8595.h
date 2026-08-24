#pragma once
// rgb_ite8595.h — Monitor RGB LED control via ITE 8595 USB HID controller.
//
// Uses the Gigabyte RGB Fusion 2.0 USB protocol over HID feature reports.
// Tested working with: Gigabyte Aorus FO32U2P monitor rear RGB LED.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <hidapi.h>

namespace pacza {

// USB identifiers
inline constexpr uint16_t kIteVid = 0x048D;
inline constexpr uint16_t kItePid8595 = 0x8295;
inline constexpr uint16_t kItePid8297 = 0x8297;
inline constexpr uint16_t kItePid5702 = 0x5702;
inline constexpr uint16_t kItePid5711 = 0x5711;

// HID constants
inline constexpr uint8_t kIteReportId = 0xCC;
inline constexpr int kIteReportSize = 65;  // report_id + 64 bytes

enum class IteEffect : uint8_t {
    None = 0,
    Static = 1,
    Pulse = 2,
    Blinking = 3,
    ColorCycle = 4,
    Wave = 6,
    Random = 8,
    DFlash = 15,
};

enum class IteSpeed : uint8_t {
    Slowest = 0,
    Slower = 1,
    Normal = 2,
    Faster = 3,
    Fastest = 4,
    Ludicrous = 5,
};

enum class IteChannel : uint8_t {
    Led1 = 0, Led2 = 1, Led3 = 2, Led4 = 3,
    Led5 = 4, Led6 = 5, Led7 = 6, Led8 = 7,
    Sync = 255,
};

struct IteDeviceInfo {
    std::string path;
    uint16_t vendor_id = 0;
    uint16_t product_id = 0;
    std::string firmware_version;
    std::string device_name;
    std::string chip_id;
    int num_channels = 8;
    bool supports_gen2 = false;
    bool supports_save = false;
};

class Ite8595Controller {
public:
    Ite8595Controller() = default;
    ~Ite8595Controller();

    Ite8595Controller(const Ite8595Controller&) = delete;
    Ite8595Controller& operator=(const Ite8595Controller&) = delete;

    // Open the first available ITE controller. Returns false if none found.
    bool open_first();
    void close();
    bool is_open() const { return dev_ != nullptr; }

    IteDeviceInfo get_device_info();
    void reset_controller();
    void set_color(IteChannel channel, uint8_t r, uint8_t g, uint8_t b, int brightness = 90);
    void set_effect(IteChannel channel, IteEffect effect,
                    uint8_t r, uint8_t g, uint8_t b,
                    IteSpeed speed = IteSpeed::Normal, int brightness = 90);
    void turn_off();

private:
    void send_feature(const uint8_t* data, size_t len);
    std::vector<uint8_t> get_feature();
    void send_cmd(uint8_t cmd, uint8_t a = 0, uint8_t b = 0);
    void apply();

    hid_device* dev_ = nullptr;
    std::string path_;
};

}  // namespace pacza
