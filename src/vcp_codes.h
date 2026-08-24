#pragma once
// vcp_codes.h — shared DDC/CI VCP feature codes.
//
// Canonical definitions used by both the DDC/CI module (monitor_ddc) and the
// RealTek HID module (realtek_hid, which writes some standard VCP codes via
// the 1-byte HID message format). Kept in one header so both modules can be
// included in the same translation unit without redefinition errors.

#include <cstdint>

namespace pacza {

// Standard DDC/CI VCP codes
inline constexpr uint8_t kVcpBrightness = 0x10;
inline constexpr uint8_t kVcpContrast = 0x12;
inline constexpr uint8_t kVcpColorPreset = 0x14;
inline constexpr uint8_t kVcpRedGain = 0x16;
inline constexpr uint8_t kVcpGreenGain = 0x18;
inline constexpr uint8_t kVcpBlueGain = 0x1A;
inline constexpr uint8_t kVcpInputSource = 0x60;
inline constexpr uint8_t kVcpAudioVolume = 0x62;
inline constexpr uint8_t kVcpSharpness = 0x87;
inline constexpr uint8_t kVcpPowerMode = 0xD6;

// Gigabyte AORUS gaming features (RealTek RTD controller, VCP 0xE0-0xFF)
inline constexpr uint8_t kVcpCrosshair = 0xE2;
inline constexpr uint8_t kVcpOverdrive = 0xE4;
inline constexpr uint8_t kVcpBlackEqualizer = 0xE3;  // verified 2026-08-10 (was wrongly 0xE5)
inline constexpr uint8_t kVcpDashboard = 0xE7;
inline constexpr uint8_t kVcpGamingTimer = 0xE8;
inline constexpr uint8_t kVcpFreesync = 0xEB;
inline constexpr uint8_t kVcpAim = 0xEE;
inline constexpr uint8_t kVcpPipMode = 0xF2;
inline constexpr uint8_t kVcpColorVibrance = 0xF0;

}  // namespace pacza
