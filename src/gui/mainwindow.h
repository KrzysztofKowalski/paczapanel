#pragma once
// mainwindow.h — Pacza Control Center main window (Qt6 Widgets).
//
// C++23 port of src/gui_app.py MainWindow. Hosts the four tabs
// (Display, Monitor RGB, Case RGB, Gaming) in a QTabWidget, a status
// bar and a footer. Backend calls run in-process (no sudo subprocess).

#include <QMainWindow>

class QLabel;
class QTabWidget;

namespace pacza {

class DisplayTab;
class MonitorRgbTab;
class CaseRgbTab;
class GamingTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void on_tab_changed(int index);

private:
    QTabWidget* tabs_ = nullptr;
    DisplayTab* display_tab_ = nullptr;
    MonitorRgbTab* monitor_rgb_tab_ = nullptr;
    CaseRgbTab* case_rgb_tab_ = nullptr;
    GamingTab* gaming_tab_ = nullptr;
};

}  // namespace pacza
