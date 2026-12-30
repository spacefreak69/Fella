#pragma once

#include <QObject>
#include <QTimer>

#include <memory>
#include <random>

#include "config.h"

namespace fella {

QString pickMood(const QString& current, std::mt19937& rng);

class MoodController : public QObject {
    Q_OBJECT

public:
    explicit MoodController(const Config& config, QObject* parent = nullptr,
                            std::unique_ptr<std::mt19937> rng = nullptr);

    QString state() const { return pink_ ? PINK_STATE : state_; }
    bool isPink() const { return pink_; }
    bool isRunning() const { return running_; }
    bool isPaused() const { return paused_; }

public slots:
    void start();
    void stop();
    void setPaused(bool paused);
    void applyConfig(const Config& config);
    void triggerPink();

signals:
    void stateChanged(const QString& state);

private slots:
    void endPink();
    void advanceMood();

private:
    void scheduleMood();
    void emitState();

    Config config_;
    std::mt19937 rng_;
    QString state_ = BASE_STATES.first();
    bool pink_ = false;
    bool running_ = false;
    bool paused_ = false;
    QTimer* moodTimer_ = nullptr;
    QTimer* pinkTimer_ = nullptr;
};

}  // namespace fella
