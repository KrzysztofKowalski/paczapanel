#pragma once
// display_tab.h — Monitor OSD settings via DDC/CI (Display tab).
//
// C++23 port of src/gui_app.py DisplayTab. Reads current state through
// MonitorCache (background polling — instant tab switches) and writes through
// the hybrid path used by the CLI: RealTek HID first (native FO32U2P path),
// DDC/CI as fallback.

#include <QWidget>

#include "monitor_ddc.h"

class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

namespace pacza {

class DisplayTab : public QWidget {
    Q_OBJECT
public:
    explicit DisplayTab(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void on_brightness();
    void on_contrast();
    void on_sharpness();
    void on_preset(const QString& text);
    void on_rgb();
    void on_input(const QString& text);
    void on_save();

private:
    void show_status(const QString& message, bool is_error = false);
    void apply_state(const MonitorState& state, const std::vector<MonitorInfo>& monitors);

    QLabel* info_label_ = nullptr;
    QLabel* loading_ = nullptr;

    QSlider* brightness_slider_ = nullptr;
    QSpinBox* brightness_spin_ = nullptr;
    QSlider* contrast_slider_ = nullptr;
    QSpinBox* contrast_spin_ = nullptr;
    QSlider* sharpness_slider_ = nullptr;
    QSpinBox* sharpness_spin_ = nullptr;
    QComboBox* preset_combo_ = nullptr;
    QSlider* r_slider_ = nullptr;
    QSpinBox* r_spin_ = nullptr;
    QSlider* g_slider_ = nullptr;
    QSpinBox* g_spin_ = nullptr;
    QSlider* b_slider_ = nullptr;
    QSpinBox* b_spin_ = nullptr;
    QComboBox* input_combo_ = nullptr;
};

}  // namespace pacza
