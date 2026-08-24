#include "mainwindow.h"

#include "case_rgb_tab.h"
#include "display_tab.h"
#include "gaming_tab.h"
#include "monitor_cache.h"
#include "monitor_rgb_tab.h"

#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace pacza {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Pacza Control Center");
    setMinimumSize(760, 520);

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    tabs_ = new QTabWidget(central);
    display_tab_ = new DisplayTab(tabs_);
    monitor_rgb_tab_ = new MonitorRgbTab(tabs_);
    case_rgb_tab_ = new CaseRgbTab(tabs_);
    gaming_tab_ = new GamingTab(tabs_);

    tabs_->addTab(display_tab_, QString::fromUtf8("🖥  Display (OSD)"));
    tabs_->addTab(monitor_rgb_tab_, QString::fromUtf8("💡  RGB Monitora"));
    tabs_->addTab(case_rgb_tab_, QString::fromUtf8("🏠  RGB Obudowy"));
    tabs_->addTab(gaming_tab_, QString::fromUtf8("🎮  Gaming"));
    connect(tabs_, &QTabWidget::currentChanged, this, &MainWindow::on_tab_changed);
    layout->addWidget(tabs_, 1);

    statusBar()->showMessage(QString::fromUtf8("Gotowy — wybierz zakładkę aby rozpocząć"));

    auto* footer = new QLabel(
        QString::fromUtf8("Pacza Control Center  •  Gigabyte Aorus FO32U2P  •  "
                          "ITE 8595 RGB  •  ASUS AURA  •  KDE Plasma 6"),
        central);
    footer->setAlignment(Qt::AlignCenter);
    footer->setStyleSheet(QString::fromUtf8("color: #888; padding: 4px; font-size: 11px;"));
    layout->addWidget(footer);

    // Sized so every control is visible without scrolling (no QScrollArea).
    resize(900, 600);

    // Start the background DDC/CI poller — tabs read from it instantly.
    MonitorCache::instance().start();

    // Delayed first refresh — lets the window paint before we start work.
    QTimer::singleShot(200, this, [this] { on_tab_changed(0); });
}

void MainWindow::on_tab_changed(int index) {
    QWidget* w = tabs_->widget(index);
    if (w == display_tab_) {
        statusBar()->showMessage(QString::fromUtf8("Odczyt ustawień monitora przez DDC/CI…"));
        QTimer::singleShot(50, display_tab_, &DisplayTab::refresh);
    } else if (w == monitor_rgb_tab_) {
        statusBar()->showMessage(QString::fromUtf8("Wykrywanie kontrolera ITE 8595…"));
        QTimer::singleShot(50, monitor_rgb_tab_, &MonitorRgbTab::refresh);
    } else if (w == case_rgb_tab_) {
        statusBar()->showMessage(QString::fromUtf8("Wykrywanie kontrolera ASUS AURA…"));
        QTimer::singleShot(50, case_rgb_tab_, &CaseRgbTab::refresh);
    } else if (w == gaming_tab_) {
        statusBar()->showMessage(QString::fromUtf8("Odczyt ustawień gaming…"));
        QTimer::singleShot(50, gaming_tab_, &GamingTab::refresh);
    }
}

}  // namespace pacza
