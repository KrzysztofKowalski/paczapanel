#pragma once
// monitor_ddc.h — monitor display settings control via DDC/CI.
//
// Uses the `ddcutil` command-line tool over I2C (DDC/CI protocol).
// Tested with: Gigabyte Aorus FO32U2P (QD-OLED), RealTek controller.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "vcp_codes.h"

namespace pacza {

struct MonitorInfo {
    int display_num = 0;
    std::string i2c_bus;
    std::string drm_connector;
    std::string mfg_id;
    std::string model;
    int product_code = 0;
    std::string serial_number;
    std::string vcp_version;
};

struct MonitorState {
    int brightness = 0;
    int contrast = 0;
    int sharpness = 0;
    std::string color_preset;
    int red_gain = 0;
    int green_gain = 0;
    int blue_gain = 0;
    std::string input_source;
    int audio_volume = 0;
    std::string power_mode;
};

struct GamingState {
    int crosshair = 0;
    int overdrive = 0;
    int black_equalizer = 0;
    bool freesync = false;
    bool aim_assist = false;
    int gaming_timer = 0;
    bool dashboard = false;
    int pip_mode = 0;
    int color_vibrance = 0;
};

// Run a ddcutil command; returns stdout. Throws std::runtime_error on failure.
std::string run_ddcutil(const std::vector<std::string>& args, int display = -1);

std::vector<MonitorInfo> detect_monitors();
MonitorState get_monitor_state(int display = 1);
GamingState get_all_gaming_state(int display = 1);

// ── Setters (all throw std::runtime_error on failure) ──
void set_brightness(int value, int display = 1);
void set_contrast(int value, int display = 1);
void set_sharpness(int value, int display = 1);
void set_color_preset(const std::string& preset, int display = 1);
void set_rgb_gains(int red, int green, int blue, int display = 1);
void set_input_source(const std::string& source, int display = 1);
void set_power_mode(bool on, int display = 1);
void save_settings(int display = 1);
std::string get_capabilities(int display = 1);

// ── Gaming setters ──
void set_crosshair(int mode, int display = 1);
void set_overdrive(int mode, int display = 1);
void set_black_equalizer(int value, int display = 1);
void set_freesync(bool enabled, int display = 1);
void set_aim_assist(bool enabled, int display = 1);
void set_gaming_timer(int value, int display = 1);
void set_dashboard(bool enabled, int display = 1);
void set_pip_mode(int mode, int display = 1);
void set_color_vibrance(int value, int display = 1);

}  // namespace pacza
