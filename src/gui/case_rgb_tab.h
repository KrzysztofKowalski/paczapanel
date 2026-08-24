#pragma once
// case_rgb_tab.h — Case/motherboard RGB control via ASUS AURA (Case RGB tab).
//
// C++23 port of src/gui_app.py CaseRgbTab. Uses AuraController
// (0b05:19af, hidraw write protocol from OpenRGB).
//
// NOTE: rgb_aura.h is being created by a parallel agent — this tab is a
// dependency on that header. The API used here mirrors Ite8595Controller
// conventions (open_first() returning bool, set_static/set_breathing/
// set_color_cycle/turn_off taking r,g,b).

#include <QColor>
#include <QFutureWatcher>
#include <QHash>
#include <QWidget>

class QLabel;
class QPushButton;
class QSlider;

namespace pacza {

class CaseRgbTab : public QWidget {
    Q_OBJECT
public:
    explicit CaseRgbTab(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void on_apply();

private:
    void show_status(const QString& message, bool is_error = false);

    QLabel* info_label_ = nullptr;
    QLabel* loading_ = nullptr;
    QPushButton* color_btn_ = nullptr;
    QSlider* speed_slider_ = nullptr;
    QLabel* speed_label_ = nullptr;
    QColor color_{0, 0, 255};
    QHash<int, QPushButton*> effect_btns_;

    QFutureWatcher<bool>* refresh_watcher_ = nullptr;
};

}  // namespace pacza
