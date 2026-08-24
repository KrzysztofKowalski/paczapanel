#include "monitor_rgb_tab.h"

#include "rgb_ite8595.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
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

}  // namespace

MonitorRgbTab::MonitorRgbTab(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    info_label_ = new QLabel(QString::fromUtf8("Wykrywanie kontrolera ITE 8595…"), this);
    info_label_->setStyleSheet(QString::fromUtf8("font-weight: bold; font-size: 13px;"));
    layout->addWidget(info_label_);

    // ── Color ──
    auto* g1 = make_group(QString::fromUtf8("🎨 Kolor LED"), this);
    auto* cr = new QHBoxLayout;
    cr->setContentsMargins(0, 0, 0, 0);
    cr->setSpacing(6);
    color_btn_ = new QPushButton(g1);
    color_btn_->setFixedSize(48, 48);
    color_btn_->setCursor(Qt::PointingHandCursor);
    auto update_color_style = [this] {
        color_btn_->setStyleSheet(
            QString::fromUtf8("QPushButton { background-color: rgb(%1,%2,%3);"
                              " border: 2px solid #555; border-radius: 6px; }"
                              "QPushButton:hover { border-color: #888; }")
                .arg(color_.red())
                .arg(color_.green())
                .arg(color_.blue()));
    };
    update_color_style();
    connect(color_btn_, &QPushButton::clicked, this, [this, update_color_style] {
        QColor c = QColorDialog::getColor(color_, this, QString::fromUtf8("Wybierz kolor LED"));
        if (c.isValid()) {
            color_ = c;
            update_color_style();
        }
    });
    cr->addWidget(color_btn_);
    cr->addWidget(new QLabel(QString::fromUtf8("Kliknij, aby wybrać kolor"), g1));
    cr->addStretch();
    g1->layout()->addItem(cr);
    layout->addWidget(g1);

    // ── Effects ──
    auto* g2 = make_group(QString::fromUtf8("✨ Efekty"), this);
    auto* ew = new QWidget(g2);
    auto* el = new QHBoxLayout(ew);
    el->setContentsMargins(0, 0, 0, 0);
    el->setSpacing(4);
    auto* grp = new QButtonGroup(ew);
    grp->setExclusive(true);
    struct { const char* name; int id; } effects[] = {
        {"Statyczny", 0}, {"Pulsowanie", 1}, {"Miganie", 2},
        {"Tęcza", 3}, {"Fala", 4}, {"Wyłącz", 5},
    };
    for (const auto& [name, id] : effects) {
        auto* btn = new QPushButton(QString::fromUtf8(name), ew);
        btn->setCheckable(true);
        btn->setFixedHeight(32);
        btn->setCursor(Qt::PointingHandCursor);
        grp->addButton(btn, id);
        el->addWidget(btn);
        effect_btns_[id] = btn;
    }
    g2->layout()->addWidget(ew);

    auto* sr = new QHBoxLayout;
    sr->setContentsMargins(0, 0, 0, 0);
    sr->addWidget(new QLabel(QString::fromUtf8("Prędkość:"), g2));
    speed_combo_ = new QComboBox(g2);
    speed_combo_->addItems({QString::fromUtf8("Najwolniejsza"), QString::fromUtf8("Wolna"),
                            QString::fromUtf8("Normalna"), QString::fromUtf8("Szybka"),
                            QString::fromUtf8("Bardzo szybka"), QString::fromUtf8("Maksymalna")});
    sr->addWidget(speed_combo_, 1);
    g2->layout()->addItem(sr);

    auto* apply_btn = new QPushButton(QString::fromUtf8("▶ Zastosuj efekt"), g2);
    apply_btn->setStyleSheet(
        QString::fromUtf8("QPushButton { background-color: #2a6; color: white; font-weight: bold;"
                          " padding: 8px; border-radius: 4px; }"
                          "QPushButton:hover { background-color: #3b7; }"));
    connect(apply_btn, &QPushButton::clicked, this, &MonitorRgbTab::on_apply);
    g2->layout()->addWidget(apply_btn);
    layout->addWidget(g2);

    loading_ = new QLabel(QString(), this);
    loading_->setStyleSheet(QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setAlignment(Qt::AlignCenter);
    layout->addWidget(loading_);

    layout->addStretch();
}

void MonitorRgbTab::show_status(const QString& message, bool is_error) {
    if (auto* mw = qobject_cast<QMainWindow*>(window())) {
        mw->statusBar()->showMessage(message);
    }
    loading_->setStyleSheet(is_error ? QString::fromUtf8("color: #e74c3c; font-style: italic;")
                                     : QString::fromUtf8("color: #3daee9; font-style: italic;"));
    loading_->setText(message);
}

void MonitorRgbTab::refresh() {
    show_status(QString::fromUtf8("⏳ Wykrywanie ITE 8595…"));

    // HID open/read off the GUI thread — keeps the UI responsive.
    auto* watcher = new QFutureWatcher<MonitorRgbRefreshResult>(this);
    refresh_watcher_ = watcher;
    connect(watcher, &QFutureWatcher<MonitorRgbRefreshResult>::finished, this, [this, watcher] {
        if (refresh_watcher_ != watcher) {
            watcher->deleteLater();
            return;
        }
        refresh_watcher_ = nullptr;
        try {
            auto r = watcher->result();
            if (!r.detected) {
                info_label_->setText(QString::fromUtf8("❌ Nie wykryto ITE 8595\n   (podłącz kabel USB upstream)"));
                show_status(QString::fromUtf8("Nie wykryto ITE 8595"), true);
            } else {
                info_label_->setText(QString::fromUtf8("✅ ") + QString::fromStdString(r.device_name));
                show_status(QString::fromUtf8("✅ ITE 8595 gotowy"));
            }
        } catch (const std::exception& e) {
            info_label_->setText(QString::fromUtf8("❌ Nie wykryto ITE 8595\n   (podłącz kabel USB upstream)"));
            show_status(QString::fromUtf8("Błąd: ") + QString::fromUtf8(e.what()), true);
        }
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([] {
        MonitorRgbRefreshResult r;
        try {
            Ite8595Controller ctrl;
            if (ctrl.open_first()) {
                r.detected = true;
                r.device_name = ctrl.get_device_info().device_name;
            }
        } catch (...) {
        }
        return r;
    }));
}

void MonitorRgbTab::on_apply() {
    int effect = -1;
    for (auto it = effect_btns_.begin(); it != effect_btns_.end(); ++it) {
        if (it.value()->isChecked()) {
            effect = it.key();
            break;
        }
    }
    if (effect < 0) {
        show_status(QString::fromUtf8("Wybierz efekt przed zastosowaniem"), true);
        return;
    }

    int r = color_.red();
    int g = color_.green();
    int b = color_.blue();
    auto speed = static_cast<IteSpeed>(speed_combo_->currentIndex());

    static const char* names[] = {"Statyczny", "Pulsowanie", "Miganie", "Tęcza", "Fala", "Wyłączony"};
    show_status(QString::fromUtf8("✨ Ustawianie efektu: %1…").arg(QString::fromUtf8(names[effect])));

    try {
        Ite8595Controller ctrl;
        if (!ctrl.open_first()) {
            show_status(QString::fromUtf8("Nie wykryto ITE 8595"), true);
            return;
        }
        switch (effect) {
            case 0: ctrl.set_color(IteChannel::Sync, r, g, b); break;
            case 1: ctrl.set_effect(IteChannel::Sync, IteEffect::Pulse, r, g, b, speed); break;
            case 2: ctrl.set_effect(IteChannel::Sync, IteEffect::Blinking, r, g, b, speed); break;
            case 3: ctrl.set_effect(IteChannel::Sync, IteEffect::ColorCycle, r, g, b, speed); break;
            case 4: ctrl.set_effect(IteChannel::Sync, IteEffect::Wave, r, g, b, speed); break;
            case 5: ctrl.turn_off(); break;
            default: break;
        }
        show_status(QString::fromUtf8("✅ Efekt zastosowany"));
    } catch (const std::exception& e) {
        show_status(QString::fromUtf8("❌ Błąd: ") + QString::fromUtf8(e.what()), true);
        QMessageBox::warning(this, QString::fromUtf8("Błąd efektu"), QString::fromUtf8(e.what()));
    }
}

}  // namespace pacza
