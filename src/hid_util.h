#pragma once
// hid_util.h — dynamic HID device discovery via sysfs.
//
// Finds the /dev/hidraw* node for a USB device by its VID:PID, scanning
// /sys/class/hidraw/*/device/uevent. No hardcoded device paths.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pacza {

// Find the first /dev/hidraw* node matching the given USB vendor/product IDs.
// Returns empty optional if not found.
std::optional<std::string> find_hidraw(uint16_t vid, uint16_t pid);

// Find ALL /dev/hidraw* nodes matching the given USB vendor/product IDs.
std::vector<std::string> find_all_hidraw(uint16_t vid, uint16_t pid);

// Parse a hex color string "RRGGBB" (with or without '#') into RGB bytes.
// Returns false on malformed input.
bool parse_hex_color(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b);

}  // namespace pacza
