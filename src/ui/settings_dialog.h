#pragma once

#include <QDialog>

#include "config.h"

class QCheckBox;
class QDoubleSpinBox;
class QPlainTextEdit;
class QSpinBox;

namespace fella {

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(const Config& config, QWidget* parent = nullptr);

    Config resultConfig() const { return result_; }

public slots:
    void accept() override;

private:
    static QDoubleSpinBox* makeSecondsSpin(double low, double high);

    Config config_;
    Config result_;

    QSpinBox* scale_ = nullptr;
    QSpinBox* fps_ = nullptr;
    QCheckBox* alwaysOnTop_ = nullptr;
    QDoubleSpinBox* speed_ = nullptr;
    QDoubleSpinBox* idleMin_ = nullptr;
    QDoubleSpinBox* idleMax_ = nullptr;
    QDoubleSpinBox* moodMin_ = nullptr;
    QDoubleSpinBox* moodMax_ = nullptr;
    QSpinBox* clicksForPink_ = nullptr;
    QDoubleSpinBox* clickWindow_ = nullptr;
    QDoubleSpinBox* pinkDuration_ = nullptr;
    QCheckBox* seekDoom_ = nullptr;
    QCheckBox* fullscreenOverlay_ = nullptr;
    QDoubleSpinBox* pollInterval_ = nullptr;
    QPlainTextEdit* doomProcesses_ = nullptr;
};

}  // namespace fella
