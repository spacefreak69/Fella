#include "settings_dialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QVBoxLayout>

namespace fella {

QDoubleSpinBox* SettingsDialog::makeSecondsSpin(double low, double high) {
    auto* spin = new QDoubleSpinBox();
    spin->setRange(low, high);
    spin->setDecimals(2);
    spin->setSingleStep(0.5);
    spin->setSuffix(" s");
    return spin;
}

SettingsDialog::SettingsDialog(const Config& config, QWidget* parent)
    : QDialog(parent), config_(config), result_(config) {
    setWindowTitle("fella settings");
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
    setMinimumWidth(420);

    scale_ = new QSpinBox();
    scale_->setRange(1, 8);
    scale_->setSuffix("x");
    scale_->setValue(config.scale);

    fps_ = new QSpinBox();
    fps_->setRange(15, 144);
    fps_->setSuffix(" fps");
    fps_->setValue(config.fps);

    alwaysOnTop_ = new QCheckBox("Always on top");
    alwaysOnTop_->setChecked(config.always_on_top);

    speed_ = makeSecondsSpin(5.0, 500.0);
    speed_->setSuffix(" px/s");
    speed_->setValue(config.wander_speed_px_s);

    idleMin_ = makeSecondsSpin(0.0, 600.0);
    idleMin_->setValue(config.idle_min_s);

    idleMax_ = makeSecondsSpin(0.0, 600.0);
    idleMax_->setValue(config.idle_max_s);

    moodMin_ = makeSecondsSpin(1.0, 3600.0);
    moodMin_->setValue(config.mood_interval_min_s);

    moodMax_ = makeSecondsSpin(1.0, 3600.0);
    moodMax_->setValue(config.mood_interval_max_s);

    clicksForPink_ = new QSpinBox();
    clicksForPink_->setRange(1, 50);
    clicksForPink_->setValue(config.clicks_for_pink);

    clickWindow_ = makeSecondsSpin(0.2, 60.0);
    clickWindow_->setValue(config.click_window_s);

    pinkDuration_ = makeSecondsSpin(0.5, 300.0);
    pinkDuration_->setValue(config.pink_duration_s);

    seekDoom_ = new QCheckBox("Walk around Doom source port windows");
    seekDoom_->setChecked(config.seek_doom);

    fullscreenOverlay_ = new QCheckBox("Overlay over fullscreen apps (click-through)");
    fullscreenOverlay_->setChecked(config.fullscreen_overlay);
    fullscreenOverlay_->setToolTip(
        "Roam inside any foreground fullscreen app without taking input. "
        "Works with borderless fullscreen; exclusive fullscreen is not supported.");

    pollInterval_ = makeSecondsSpin(0.25, 30.0);
    pollInterval_->setValue(config.tracker_poll_interval_s);

    doomProcesses_ = new QPlainTextEdit();
    doomProcesses_->setPlainText(config.doom_processes.join('\n'));
    doomProcesses_->setPlaceholderText("One executable per line");
    doomProcesses_->setFixedHeight(110);

    auto* appearance = new QGroupBox("Appearance");
    auto* appearanceForm = new QFormLayout(appearance);
    appearanceForm->addRow("Sprite scale", scale_);
    appearanceForm->addRow("Animation rate", fps_);
    appearanceForm->addRow(alwaysOnTop_);

    auto* wandering = new QGroupBox("Wandering");
    auto* wanderingForm = new QFormLayout(wandering);
    wanderingForm->addRow("Speed", speed_);
    wanderingForm->addRow("Idle minimum", idleMin_);
    wanderingForm->addRow("Idle maximum", idleMax_);
    wanderingForm->addRow("Mood interval minimum", moodMin_);
    wanderingForm->addRow("Mood interval maximum", moodMax_);

    auto* interaction = new QGroupBox("Interaction");
    auto* interactionForm = new QFormLayout(interaction);
    interactionForm->addRow("Clicks for pink", clicksForPink_);
    interactionForm->addRow("Click window", clickWindow_);
    interactionForm->addRow("Pink duration", pinkDuration_);

    auto* doom = new QGroupBox("Doom source ports");
    auto* doomLayout = new QVBoxLayout(doom);
    auto* doomForm = new QFormLayout();
    doomForm->addRow(seekDoom_);
    doomForm->addRow("Re-scan interval", pollInterval_);
    doomLayout->addLayout(doomForm);
    doomLayout->addWidget(doomProcesses_);

    auto* fullscreen = new QGroupBox("Fullscreen");
    auto* fullscreenLayout = new QVBoxLayout(fullscreen);
    fullscreenLayout->addWidget(fullscreenOverlay_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(appearance);
    layout->addWidget(wandering);
    layout->addWidget(interaction);
    layout->addWidget(doom);
    layout->addWidget(fullscreen);
    layout->addWidget(buttons);
}

void SettingsDialog::accept() {
    QStringList names;
    for (const QString& line : doomProcesses_->toPlainText().split('\n')) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            names.append(trimmed);
        }
    }
    result_ = config_;
    result_.scale = scale_->value();
    result_.fps = fps_->value();
    result_.wander_speed_px_s = speed_->value();
    result_.idle_min_s = idleMin_->value();
    result_.idle_max_s = idleMax_->value();
    result_.mood_interval_min_s = moodMin_->value();
    result_.mood_interval_max_s = moodMax_->value();
    result_.clicks_for_pink = clicksForPink_->value();
    result_.click_window_s = clickWindow_->value();
    result_.pink_duration_s = pinkDuration_->value();
    result_.always_on_top = alwaysOnTop_->isChecked();
    result_.seek_doom = seekDoom_->isChecked();
    result_.fullscreen_overlay = fullscreenOverlay_->isChecked();
    result_.tracker_poll_interval_s = pollInterval_->value();
    result_.doom_processes = names;
    result_.normalize();
    QDialog::accept();
}

}  // namespace fella
