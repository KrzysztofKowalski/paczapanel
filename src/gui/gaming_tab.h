#pragma once
// gaming_tab.h — Gaming OSD features (Gaming tab).
//
// C++23 port of src/gui_app.py GamingTab. Reads state through
// MonitorCache (background polling — instant tab switches) and writes through
// the hybrid path used by the CLI: RealTek HID first, DDC/CI as fallback.

#include <QWidget>

#include "monitor_ddc.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

namespace pacza {

class GamingTab : public QWidget {
    Q_OBJECT
public:
    explicit GamingTab(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void on_crosshair(int index);
    void on_overdrive(int index);
    void on_black_equalizer();
    void on_freesync(int state);
    void on_aim(int state);
    void on_timer(int value);
    void on_dashboard(int state);
    void on_pip(int index);
    void on_refresh_osd(int state);

private:
    void show_status(const QString& message, bool is_error = false);
    void apply_state(const GamingState& state);

    QLabel* info_label_ = nullptr;
    QLabel* loading_ = nullptr;
    QComboBox* crosshair_combo_ = nullptr;
    QComboBox* overdrive_combo_ = nullptr;
    QSlider* be_slider_ = nullptr;
    QLabel* be_label_ = nullptr;
    QCheckBox* freesync_cb_ = nullptr;
    QCheckBox* aim_cb_ = nullptr;
    QSpinBox* timer_spin_ = nullptr;
    QCheckBox* dash_cb_ = nullptr;
    QComboBox* pip_combo_ = nullptr;
    QCheckBox* refresh_osd_cb_ = nullptr;
};

}  // namespace pacza
