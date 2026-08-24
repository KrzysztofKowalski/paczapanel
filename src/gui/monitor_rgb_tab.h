#pragma once
// monitor_rgb_tab.h — Monitor rear RGB LED control via ITE 8595 (Monitor RGB tab).
//
// C++23 port of src/gui_app.py MonitorRgbTab. Uses Ite8595Controller
// (RGB Fusion 2.0 USB HID protocol) for color and effect control.

#include <QColor>
#include <QFutureWatcher>
#include <QHash>
#include <QWidget>

#include <string>

class QComboBox;
class QLabel;
class QPushButton;

namespace pacza {

// Result of an async Monitor RGB tab refresh.
struct MonitorRgbRefreshResult {
    bool detected = false;
    std::string device_name;
};

class MonitorRgbTab : public QWidget {
    Q_OBJECT
public:
    explicit MonitorRgbTab(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void on_apply();

private:
    void show_status(const QString& message, bool is_error = false);

    QLabel* info_label_ = nullptr;
    QLabel* loading_ = nullptr;
    QPushButton* color_btn_ = nullptr;
    QComboBox* speed_combo_ = nullptr;
    QColor color_{255, 0, 0};
    QHash<int, QPushButton*> effect_btns_;

    QFutureWatcher<MonitorRgbRefreshResult>* refresh_watcher_ = nullptr;
};

}  // namespace pacza
