#include "display_tab.h"

#include "monitor_cache.h"
#include "monitor_ddc.h"
#include "realtek_hid.h"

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

struct SliderRow {
    QSlider* slider;
    QSpinBox* spin;
    QWidget* widget;
};

// Horizontal row: right-aligned label + slider + spinbox (mirrors
// make_slider_row in gui_app.py).
SliderRow make_slider_row(const QString& label, int min_val, int max_val, int default_val) {
    auto* widget = new QWidget;
    auto* row = new QHBoxLayout(widget);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);

    auto* lbl = new QLabel(label, widget);
    lbl->setFixedWidth(70);
    lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row->addWidget(lbl);

    auto* slider = new QSlider(Qt::Horizontal, widget);
    slider->setRange(min_val, max_val);
    slider->setValue(default_val);
    slider->setTickInterval(10);
    slider->setTickPosition(QSlider::TicksBelow);
    row->addWidget(slider, 1);

    auto* spin = new QSpinBox(widget);
    spin->setRange(min_val, max_val);
    spin->setValue(default_val);
    spin->setFixedWidth(60);
    row->addWidget(spin);

    QObject::connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
    QObject::connect(spin, &QSpinBox::valueChanged, slider, &QSlider::setValue);

    return {slider, spin, widget};
}

QGroupBox* make_group(const QString& title, QWidget* parent) {
    auto* group = new QGroupBox(title, parent);
    auto* l = new QVBoxLayout(group);
    l->setContentsMargins(6, 4, 6, 6);
    l->setSpacing(4);
    return group;
}

void set_slider_value(QSlider* slider, QSpinBox* spin, int value) {
    slider->blockSignals(true);
    spin->blockSignals(true);
    slider->setValue(value);
    spin->setValue(value);
    slider->blockSignals(false);
    spin->blockSignals(false);
}

// ── Hybrid writes: RealTek HID first (native FO32U2P path), DDC/CI fallback.
// Mirrors the CLI's cmd_display behaviour.

void set_brightness_hybrid(int value) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_brightness(value);
            return;
        } catch (const std::exception&) {
            // fall through to DDC/CI
        }
    }
    set_brightness(value);
}

void set_contrast_hybrid(int value) {
    RealtekHid rt;
    if (rt.open()) {
        try {
            rt.set_contrast(value);
            return;
        } catch (const std::exception&) {
        }
    }
    set_contrast(value);
}

void set_rgb_gains_hybrid(int red, int green, int blue) {
    // RGB gains go through DDC/CI (VCP 0x16/0x18/0x1A) — confirmed working on
    // FO32U2P. The RealTek HID props 0xE004/0xE005/0xE006 are accepted by the
    // device but have NO visible effect, so trying HID first silently swallows
    // the write and never falls back. (Verified 2026-08-10.)
    set_rgb_gains(red, green, blue);
}

void set_color_preset_hybrid(const QString& text) {
    QString key = text.toLower();
    if (key == QString::fromUtf8("user1")) key = QString::fromUtf8("user");

    RealtekHid rt;
    if (rt.open()) {
        try {
            int mode = 0;
            if (key == QString::fromUtf8("srgb")) mode = 5;
            else if (key == QString::fromUtf8("user")) mode = 3;
            rt.set_color_mode(mode);
            return;
        } catch (const std::exception&) {
        }
    }
    set_color_preset(key.toStdString());
}

}  // namespace

DisplayTab::DisplayTab(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    info_label_ = new QLabel(QString::fromUtf8("Wykrywanie monitora…"), this);
    info_label_->setStyleSheet(QString::fromUtf8("font-weight: bold; font-size: 13px;"));
    layout->addWidget(info_label_);

    auto* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(6);

    // ── Brightness ──
    auto* g1 = make_group(QString::fromUtf8("☀ Jasność"), this);
    auto br = make_slider_row(QString::fromUtf8("Jasność:"), 0, 100, 50);
    brightness_slider_ = br.slider;
    brightness_spin_ = br.spin;
    connect(brightness_slider_, &QSlider::sliderReleased, this, &DisplayTab::on_brightness);
    g1->layout()->addWidget(br.widget);
    grid->addWidget(g1, 0, 0);

    // ── Contrast ──
    auto* g2 = make_group(QString::fromUtf8("◐ Kontrast"), this);
    auto cr = make_slider_row(QString::fromUtf8("Kontrast:"), 0, 100, 50);
    contrast_slider_ = cr.slider;
    contrast_spin_ = cr.spin;
    connect(contrast_slider_, &QSlider::sliderReleased, this, &DisplayTab::on_contrast);
    g2->layout()->addWidget(cr.widget);
    grid->addWidget(g2, 1, 0);

    // ── Sharpness ──
    auto* g3 = make_group(QString::fromUtf8("🔍 Ostrość"), this);
    auto sr = make_slider_row(QString::fromUtf8("Ostrość:"), 0, 10, 5);
    sharpness_slider_ = sr.slider;
    sharpness_spin_ = sr.spin;
    connect(sharpness_slider_, &QSlider::sliderReleased, this, &DisplayTab::on_sharpness);
    g3->layout()->addWidget(sr.widget);
    grid->addWidget(g3, 2, 0);

    // ── Color Preset ──
    auto* g4 = make_group(QString::fromUtf8("🎨 Preset kolorów"), this);
    auto* pr = new QHBoxLayout;
    pr->setContentsMargins(0, 0, 0, 0);
    pr->addWidget(new QLabel(QString::fromUtf8("Tryb:"), g4));
    preset_combo_ = new QComboBox(g4);
    preset_combo_->addItems({QString::fromUtf8("sRGB"), QString::fromUtf8("Native"),
                             QString::fromUtf8("5000K"), QString::fromUtf8("6500K"),
                             QString::fromUtf8("7500K"), QString::fromUtf8("9300K"),
                             QString::fromUtf8("User1")});
    connect(preset_combo_, &QComboBox::currentTextChanged, this, &DisplayTab::on_preset);
    pr->addWidget(preset_combo_, 1);
    g4->layout()->addItem(pr);
    grid->addWidget(g4, 3, 0);

    // ── RGB Gains ──
    auto* g5 = make_group(QString::fromUtf8("📊 Wzmocnienie RGB"), this);
    auto rr = make_slider_row(QString::fromUtf8("R:"), 50, 200, 128);
    r_slider_ = rr.slider;
    r_spin_ = rr.spin;
    g5->layout()->addWidget(rr.widget);
    auto gr = make_slider_row(QString::fromUtf8("G:"), 50, 200, 128);
    g_slider_ = gr.slider;
    g_spin_ = gr.spin;
    g5->layout()->addWidget(gr.widget);
    auto bb = make_slider_row(QString::fromUtf8("B:"), 50, 200, 128);
    b_slider_ = bb.slider;
    b_spin_ = bb.spin;
    g5->layout()->addWidget(bb.widget);
    auto* apply_rgb = new QPushButton(QString::fromUtf8("Zastosuj RGB"), g5);
    connect(apply_rgb, &QPushButton::clicked, this, &DisplayTab::on_rgb);
    g5->layout()->addWidget(apply_rgb);
    grid->addWidget(g5, 0, 1, 4, 1);

    // ── Input Source ──
    auto* g6 = make_group(QString::fromUtf8("🔌 Źródło sygnału"), this);
    auto* sr2 = new QHBoxLayout;
    sr2->setContentsMargins(0, 0, 0, 0);
    sr2->addWidget(new QLabel(QString::fromUtf8("Wejście:"), g6));
    input_combo_ = new QComboBox(g6);
    input_combo_->addItems({QString::fromUtf8("DisplayPort-1"), QString::fromUtf8("DisplayPort-2"),
                            QString::fromUtf8("HDMI-1")});
    connect(input_combo_, &QComboBox::currentTextChanged, this, &DisplayTab::on_input);
    sr2->addWidget(input_combo_, 1);
    g6->layout()->addItem(sr2);
    grid->addWidget(g6, 4, 1);

    layout->addLayout(grid, 1);

    loading_ = new QLabel(QString(), this);
    loading_->setStyleSheet(QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setAlignment(Qt::AlignCenter);
    layout->addWidget(loading_);

    // ── Actions ──
    auto* ar = new QHBoxLayout;
    ar->setContentsMargins(0, 0, 0, 0);
    auto* refresh_btn = new QPushButton(QString::fromUtf8("🔄 Odśwież"), this);
    connect(refresh_btn, &QPushButton::clicked, this, &DisplayTab::refresh);
    ar->addWidget(refresh_btn);
    auto* save_btn = new QPushButton(QString::fromUtf8("💾 Zapisz w monitorze"), this);
    connect(save_btn, &QPushButton::clicked, this, &DisplayTab::on_save);
    ar->addWidget(save_btn);
    ar->addStretch();
    layout->addLayout(ar);

    // Live updates from the background MonitorCache poll.
    auto& cache = MonitorCache::instance();
    connect(&cache, &MonitorCache::stateUpdated, this, [this] {
        auto& c = MonitorCache::instance();
        apply_state(c.state(), c.monitors());
    });
    connect(&cache, &MonitorCache::monitorsUpdated, this, [this] {
        auto& c = MonitorCache::instance();
        apply_state(c.state(), c.monitors());
    });
}

void DisplayTab::show_status(const QString& message, bool is_error) {
    if (auto* mw = qobject_cast<QMainWindow*>(window())) {
        mw->statusBar()->showMessage(message);
    }
    loading_->setStyleSheet(is_error ? QString::fromUtf8("color: #e74c3c; font-style: italic;")
                                     : QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setText(message);
}

void DisplayTab::refresh() {
    // Read from the background MonitorCache — instant, never blocks on ddcutil.
    auto& cache = MonitorCache::instance();
    if (cache.valid()) {
        apply_state(cache.state(), cache.monitors());
        show_status(QString::fromUtf8("✅ Ustawienia odczytane"));
    } else {
        show_status(QString::fromUtf8("⏳ Odczyt ustawień monitora…"));
    }
    cache.request_refresh();
}

void DisplayTab::apply_state(const MonitorState& state,
                             const std::vector<MonitorInfo>& monitors) {
    if (monitors.empty()) {
        info_label_->setText(QString::fromUtf8("❌ Nie wykryto monitora DDC/CI"));
        return;
    }
    info_label_->setText(QString::fromUtf8("🖥 ") + QString::fromStdString(monitors.front().model));

    set_slider_value(brightness_slider_, brightness_spin_, state.brightness);
    set_slider_value(contrast_slider_, contrast_spin_, state.contrast);
    set_slider_value(sharpness_slider_, sharpness_spin_, state.sharpness);

    if (!state.color_preset.empty()) {
        QString preset = QString::fromStdString(state.color_preset);
        for (int i = 0; i < preset_combo_->count(); ++i) {
            if (preset_combo_->itemText(i).startsWith(preset, Qt::CaseInsensitive)) {
                preset_combo_->blockSignals(true);
                preset_combo_->setCurrentIndex(i);
                preset_combo_->blockSignals(false);
                break;
            }
        }
    }

    set_slider_value(r_slider_, r_spin_, state.red_gain);
    set_slider_value(g_slider_, g_spin_, state.green_gain);
    set_slider_value(b_slider_, b_spin_, state.blue_gain);

    if (!state.input_source.empty()) {
        QString src = QString::fromStdString(state.input_source);
        for (int i = 0; i < input_combo_->count(); ++i) {
            if (input_combo_->itemText(i).startsWith(src, Qt::CaseInsensitive)) {
                input_combo_->blockSignals(true);
                input_combo_->setCurrentIndex(i);
                input_combo_->blockSignals(false);
                break;
            }
        }
    }
}

void DisplayTab::on_brightness() {
    int v = brightness_slider_->value();
    show_status(QString::fromUtf8("☀ Ustawianie jasności: %1…").arg(v));
    try {
        set_brightness_hybrid(v);
        show_status(QString::fromUtf8("✅ Jasność: %1").arg(v));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd jasności"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_contrast() {
    int v = contrast_slider_->value();
    show_status(QString::fromUtf8("◐ Ustawianie kontrastu: %1…").arg(v));
    try {
        set_contrast_hybrid(v);
        show_status(QString::fromUtf8("✅ Kontrast: %1").arg(v));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd kontrastu"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_sharpness() {
    int v = sharpness_slider_->value();
    show_status(QString::fromUtf8("🔍 Ustawianie ostrości: %1…").arg(v));
    try {
        set_sharpness(v);
        show_status(QString::fromUtf8("✅ Ostrość: %1").arg(v));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd ostrości"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_preset(const QString& text) {
    if (text.isEmpty()) return;
    show_status(QString::fromUtf8("🎨 Ustawianie presetu: %1…").arg(text));
    try {
        set_color_preset_hybrid(text);
        show_status(QString::fromUtf8("✅ Preset: %1").arg(text));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd presetu"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_rgb() {
    int rv = r_slider_->value();
    int gv = g_slider_->value();
    int bv = b_slider_->value();
    show_status(QString::fromUtf8("📊 Ustawianie RGB: R=%1 G=%2 B=%3…").arg(rv).arg(gv).arg(bv));
    try {
        set_rgb_gains_hybrid(rv, gv, bv);
        show_status(QString::fromUtf8("✅ RGB: R=%1 G=%2 B=%3").arg(rv).arg(gv).arg(bv));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd RGB"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_input(const QString& text) {
    QString src;
    if (text == QString::fromUtf8("DisplayPort-1")) src = QString::fromUtf8("dp1");
    else if (text == QString::fromUtf8("DisplayPort-2")) src = QString::fromUtf8("dp2");
    else if (text == QString::fromUtf8("HDMI-1")) src = QString::fromUtf8("hdmi1");
    if (src.isEmpty()) return;

    show_status(QString::fromUtf8("🔌 Przełączanie na %1…").arg(text));
    try {
        set_input_source(src.toStdString());
        show_status(QString::fromUtf8("✅ Wejście: %1").arg(text));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd wejścia"), QString::fromUtf8(e.what()));
    }
}

void DisplayTab::on_save() {
    show_status(QString::fromUtf8("💾 Zapisywanie ustawień w monitorze…"));
    try {
        save_settings();
        show_status(QString::fromUtf8("✅ Zapisano w NVRAM monitora"));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd zapisu: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd zapisu"), QString::fromUtf8(e.what()));
    }
}

}  // namespace pacza
