#include "gaming_tab.h"

#include "monitor_cache.h"
#include "monitor_ddc.h"
#include "realtek_hid.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>

#include <QtConcurrent>

#include <stdexcept>

namespace pacza {

namespace {

QGroupBox* make_group(const QString& title, QWidget* parent) {
    auto* group = new QGroupBox(title, parent);
    auto* l = new QVBoxLayout(group);
    l->setContentsMargins(6, 4, 6, 6);
    l->setSpacing(4);
    return group;
}

// ── Hybrid writes: RealTek HID first (native FO32U2P path), DDC/CI fallback.
// Mirrors the CLI's cmd_display gaming behaviour.

void set_crosshair_hybrid(int mode) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_crosshair(mode);
            return;
        } catch (const std::exception&) {
        }
    }
    set_crosshair(mode);
}

void set_overdrive_hybrid(int mode) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_overdrive(mode);
            return;
        } catch (const std::exception&) {
        }
    }
    set_overdrive(mode);
}

void set_black_equalizer_hybrid(int value) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_black_equalizer(value);
            return;
        } catch (const std::exception&) {
        }
    }
    set_black_equalizer(value);
}

void set_freesync_hybrid(bool enabled) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_freesync(enabled);
            return;
        } catch (const std::exception&) {
        }
    }
    set_freesync(enabled);
}

void set_aim_hybrid(bool enabled) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_aim_stabilizer(enabled);
            return;
        } catch (const std::exception&) {
        }
    }
    set_aim_assist(enabled);
}

void set_gaming_timer_hybrid(int value) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_gaming_timer(value);
            return;
        } catch (const std::exception&) {
        }
    }
    set_gaming_timer(value);
}

void set_dashboard_hybrid(bool enabled) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_dashboard(enabled);
            return;
        } catch (const std::exception&) {
        }
    }
    set_dashboard(enabled);
}

void set_pip_hybrid(int mode) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_pip_mode(mode);
            return;
        } catch (const std::exception&) {
        }
    }
    set_pip_mode(mode);
}

void set_refresh_osd_hybrid(bool enabled) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_refresh_osd(enabled);
            return;
        } catch (const std::exception&) {
        }
    }
    throw std::runtime_error("Refresh OSD wymaga kontrolera RealTek HID");
}

}  // namespace

GamingTab::GamingTab(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    info_label_ = new QLabel(QString::fromUtf8("Funkcje gamingowe AORUS"), this);
    info_label_->setStyleSheet(QString::fromUtf8("font-weight: bold; font-size: 13px;"));
    layout->addWidget(info_label_);

    auto* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(6);

    // ── Crosshair ──
    auto* g1 = make_group(QString::fromUtf8("🎯 Celownik (Crosshair)"), this);
    auto* cr = new QHBoxLayout;
    cr->setContentsMargins(0, 0, 0, 0);
    cr->addWidget(new QLabel(QString::fromUtf8("Typ:"), g1));
    crosshair_combo_ = new QComboBox(g1);
    crosshair_combo_->addItems({QString::fromUtf8("Wyłączony"), QString::fromUtf8("Typ 1"),
                                QString::fromUtf8("Typ 2"), QString::fromUtf8("Typ 3"),
                                QString::fromUtf8("Typ 4")});
    connect(crosshair_combo_, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &GamingTab::on_crosshair);
    // `activated` also fires when the user re-picks the already-selected item
    // (e.g. "Wyłączony" while the combo already shows "Wyłączony"), so the
    // crosshair can always be turned off even when the DDC read reset the combo.
    connect(crosshair_combo_, qOverload<int>(&QComboBox::activated),
            this, &GamingTab::on_crosshair);
    cr->addWidget(crosshair_combo_, 1);
    g1->layout()->addItem(cr);
    grid->addWidget(g1, 0, 0);

    // ── OverDrive ──
    auto* g2 = make_group(QString::fromUtf8("⚡ OverDrive (czas reakcji)"), this);
    auto* od = new QHBoxLayout;
    od->setContentsMargins(0, 0, 0, 0);
    od->addWidget(new QLabel(QString::fromUtf8("Poziom:"), g2));
    overdrive_combo_ = new QComboBox(g2);
    overdrive_combo_->addItems({QString::fromUtf8("Wyłączony"), QString::fromUtf8("Smart"),
                                QString::fromUtf8("Balanced"), QString::fromUtf8("Picture"),
                                QString::fromUtf8("Speed")});
    connect(overdrive_combo_, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &GamingTab::on_overdrive);
    od->addWidget(overdrive_combo_, 1);
    g2->layout()->addItem(od);
    grid->addWidget(g2, 0, 1);

    // ── Black Equalizer ──
    auto* g3 = make_group(QString::fromUtf8("🌑 Black Equalizer"), this);
    auto* ber = new QHBoxLayout;
    ber->setContentsMargins(0, 0, 0, 0);
    ber->addWidget(new QLabel(QString::fromUtf8("Poziom:"), g3));
    be_slider_ = new QSlider(Qt::Horizontal, g3);
    be_slider_->setRange(0, 15);  // black EQ range is 0-15 (OSD menu; was wrongly 0-4)
    be_slider_->setValue(0);
    be_slider_->setTickInterval(1);
    be_slider_->setTickPosition(QSlider::TicksBelow);
    connect(be_slider_, &QSlider::sliderReleased, this, &GamingTab::on_black_equalizer);
    ber->addWidget(be_slider_, 1);
    be_label_ = new QLabel(QString::fromUtf8("0"), g3);
    be_label_->setFixedWidth(30);
    connect(be_slider_, &QSlider::valueChanged, be_label_,
            [this](int v) { be_label_->setText(QString::number(v)); });
    ber->addWidget(be_label_);
    g3->layout()->addItem(ber);
    grid->addWidget(g3, 1, 0);

    // ── FreeSync ──
    auto* g4 = make_group(QString::fromUtf8("🔄 FreeSync Premium Pro"), this);
    auto* fr = new QHBoxLayout;
    fr->setContentsMargins(0, 0, 0, 0);
    freesync_cb_ = new QCheckBox(QString::fromUtf8("Włączone"), g4);
    connect(freesync_cb_, &QCheckBox::checkStateChanged, this,
            [this](Qt::CheckState s) { on_freesync(s != Qt::Unchecked ? 1 : 0); });
    fr->addWidget(freesync_cb_);
    fr->addStretch();
    g4->layout()->addItem(fr);
    grid->addWidget(g4, 1, 1);

    // ── AIM Stabilizer ──
    auto* g5 = make_group(QString::fromUtf8("🔫 AIM Stabilizer"), this);
    auto* ar = new QHBoxLayout;
    ar->setContentsMargins(0, 0, 0, 0);
    aim_cb_ = new QCheckBox(QString::fromUtf8("Włączone"), g5);
    connect(aim_cb_, &QCheckBox::checkStateChanged, this,
            [this](Qt::CheckState s) { on_aim(s != Qt::Unchecked ? 1 : 0); });
    ar->addWidget(aim_cb_);
    ar->addStretch();
    g5->layout()->addItem(ar);
    grid->addWidget(g5, 2, 0);

    // ── Gaming Timer ──
    auto* g6 = make_group(QString::fromUtf8("⏱ Gaming Timer"), this);
    auto* tr = new QHBoxLayout;
    tr->setContentsMargins(0, 0, 0, 0);
    tr->addWidget(new QLabel(QString::fromUtf8("Wartość:"), g6));
    timer_spin_ = new QSpinBox(g6);
    timer_spin_->setRange(0, 99);
    timer_spin_->setValue(0);
    timer_spin_->setSuffix(QString::fromUtf8(" min"));
    connect(timer_spin_, qOverload<int>(&QSpinBox::valueChanged), this, &GamingTab::on_timer);
    tr->addWidget(timer_spin_, 1);
    g6->layout()->addItem(tr);
    grid->addWidget(g6, 2, 1);

    // ── Dashboard ──
    auto* g7 = make_group(QString::fromUtf8("📊 Dashboard (nakładka)"), this);
    auto* dr = new QHBoxLayout;
    dr->setContentsMargins(0, 0, 0, 0);
    dash_cb_ = new QCheckBox(QString::fromUtf8("Włączone"), g7);
    connect(dash_cb_, &QCheckBox::checkStateChanged, this,
            [this](Qt::CheckState s) { on_dashboard(s != Qt::Unchecked ? 1 : 0); });
    dr->addWidget(dash_cb_);
    dr->addStretch();
    g7->layout()->addItem(dr);
    grid->addWidget(g7, 3, 0);

    // ── PIP / PBP ──
    auto* g8 = make_group(QString::fromUtf8("🖼 PIP / PBP"), this);
    auto* pr = new QHBoxLayout;
    pr->setContentsMargins(0, 0, 0, 0);
    pr->addWidget(new QLabel(QString::fromUtf8("Tryb:"), g8));
    pip_combo_ = new QComboBox(g8);
    pip_combo_->addItems({QString::fromUtf8("Wyłączony"), QString::fromUtf8("PIP"),
                          QString::fromUtf8("PBP")});
    connect(pip_combo_, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &GamingTab::on_pip);
    pr->addWidget(pip_combo_, 1);
    g8->layout()->addItem(pr);
    grid->addWidget(g8, 3, 1);

    // ── FPS / Refresh Rate ──
    auto* g9 = make_group(QString::fromUtf8("🔄 FPS / Refresh Rate"), this);
    auto* rr = new QHBoxLayout;
    rr->setContentsMargins(0, 0, 0, 0);
    refresh_osd_cb_ = new QCheckBox(QString::fromUtf8("Pokaż odświeżanie (FPS)"), g9);
    connect(refresh_osd_cb_, &QCheckBox::checkStateChanged, this,
            [this](Qt::CheckState s) { on_refresh_osd(s != Qt::Unchecked ? 1 : 0); });
    rr->addWidget(refresh_osd_cb_);
    rr->addStretch();
    g9->layout()->addItem(rr);
    grid->addWidget(g9, 4, 0);

    layout->addLayout(grid, 1);

    loading_ = new QLabel(QString(), this);
    loading_->setStyleSheet(QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setAlignment(Qt::AlignCenter);
    layout->addWidget(loading_);

    auto* refresh_btn = new QPushButton(QString::fromUtf8("🔄 Odśwież ustawienia gaming"), this);
    connect(refresh_btn, &QPushButton::clicked, this, &GamingTab::refresh);
    layout->addWidget(refresh_btn);

    // Live updates from the background MonitorCache poll.
    auto& cache = MonitorCache::instance();
    connect(&cache, &MonitorCache::gamingStateUpdated, this, [this] {
        apply_state(MonitorCache::instance().gaming_state());
    });
}

void GamingTab::show_status(const QString& message, bool is_error) {
    if (auto* mw = qobject_cast<QMainWindow*>(window())) {
        mw->statusBar()->showMessage(message);
    }
    loading_->setStyleSheet(is_error ? QString::fromUtf8("color: #e74c3c; font-style: italic;")
                                     : QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setText(message);
}

void GamingTab::refresh() {
    // Read from the background MonitorCache — instant, never blocks on ddcutil.
    auto& cache = MonitorCache::instance();
    if (cache.valid()) {
        apply_state(cache.gaming_state());
        show_status(QString::fromUtf8("✅ Ustawienia gaming odczytane"));
    } else {
        show_status(QString::fromUtf8("⏳ Odczyt ustawień gaming…"));
    }
    cache.request_refresh();
}

void GamingTab::apply_state(const GamingState& s) {
    // Crosshair: DDC/CI VCP 0xE2 doesn't work on FO32U2P (always reads 0),
    // so only update the combo when the read returns a non-zero value.
    // This keeps the user's selection instead of resetting to "off".
    if (s.crosshair > 0) {
        crosshair_combo_->blockSignals(true);
        crosshair_combo_->setCurrentIndex(s.crosshair);
        crosshair_combo_->blockSignals(false);
    }

    overdrive_combo_->blockSignals(true);
    overdrive_combo_->setCurrentIndex(s.overdrive);
    overdrive_combo_->blockSignals(false);

    be_slider_->blockSignals(true);
    be_slider_->setValue(s.black_equalizer);
    be_slider_->blockSignals(false);
    be_label_->setText(QString::number(s.black_equalizer));

    freesync_cb_->blockSignals(true);
    freesync_cb_->setChecked(s.freesync);
    freesync_cb_->blockSignals(false);

    aim_cb_->blockSignals(true);
    aim_cb_->setChecked(s.aim_assist);
    aim_cb_->blockSignals(false);

    timer_spin_->blockSignals(true);
    timer_spin_->setValue(s.gaming_timer);
    timer_spin_->blockSignals(false);

    dash_cb_->blockSignals(true);
    dash_cb_->setChecked(s.dashboard);
    dash_cb_->blockSignals(false);

    pip_combo_->blockSignals(true);
    pip_combo_->setCurrentIndex(s.pip_mode);
    pip_combo_->blockSignals(false);
}

void GamingTab::on_crosshair(int index) {
    show_status(QString::fromUtf8("🎯 Ustawianie celownika: %1…").arg(index));
    try {
        set_crosshair_hybrid(index);
        show_status(QString::fromUtf8("✅ Celownik: typ %1").arg(index));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd celownika"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_overdrive(int index) {
    static const char* names[] = {"off", "smart", "balanced", "picture", "speed"};
    const char* name = (index >= 0 && index < 5) ? names[index] : "off";
    show_status(QString::fromUtf8("⚡ OverDrive: %1…").arg(QString::fromUtf8(name)));
    try {
        set_overdrive_hybrid(index);
        show_status(QString::fromUtf8("✅ OverDrive: %1").arg(QString::fromUtf8(name)));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd OverDrive"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_black_equalizer() {
    int v = be_slider_->value();
    show_status(QString::fromUtf8("🌑 Black Equalizer: %1…").arg(v));
    try {
        set_black_equalizer_hybrid(v);
        show_status(QString::fromUtf8("✅ Black EQ: %1").arg(v));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd Black EQ"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_freesync(int state) {
    bool enabled = state != 0;
    show_status(QString::fromUtf8("🔄 FreeSync: %1…").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    try {
        set_freesync_hybrid(enabled);
        show_status(QString::fromUtf8("✅ FreeSync: %1").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd FreeSync"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_aim(int state) {
    bool enabled = state != 0;
    show_status(QString::fromUtf8("🔫 AIM: %1…").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    try {
        set_aim_hybrid(enabled);
        show_status(QString::fromUtf8("✅ AIM: %1").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd AIM"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_timer(int value) {
    show_status(QString::fromUtf8("⏱ Timer: %1…").arg(value));
    try {
        set_gaming_timer_hybrid(value);
        show_status(QString::fromUtf8("✅ Timer: %1").arg(value));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd timera"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_dashboard(int state) {
    bool enabled = state != 0;
    show_status(QString::fromUtf8("📊 Dashboard: %1…").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    try {
        set_dashboard_hybrid(enabled);
        show_status(QString::fromUtf8("✅ Dashboard: %1").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd dashboard"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_pip(int index) {
    static const char* names[] = {"off", "pip", "pbp"};
    const char* name = (index >= 0 && index < 3) ? names[index] : "off";
    show_status(QString::fromUtf8("🖼 PIP/PBP: %1…").arg(QString::fromUtf8(name)));
    try {
        set_pip_hybrid(index);
        show_status(QString::fromUtf8("✅ PIP/PBP: %1").arg(QString::fromUtf8(name)));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd PIP/PBP"), QString::fromUtf8(e.what()));
    }
}

void GamingTab::on_refresh_osd(int state) {
    bool enabled = state != 0;
    show_status(QString::fromUtf8("🔄 Refresh OSD: %1…").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    try {
        set_refresh_osd_hybrid(enabled);
        show_status(QString::fromUtf8("✅ Refresh OSD: %1").arg(enabled ? QString::fromUtf8("on") : QString::fromUtf8("off")));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd Refresh OSD"), QString::fromUtf8(e.what()));
    }
}

}  // namespace pacza
