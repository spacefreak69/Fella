#include "mood.h"

#include <algorithm>
#include <random>

namespace fella {

QString pickMood(const QString& current, std::mt19937& rng) {
    QStringList choices;
    for (const QString& state : BASE_STATES) {
        if (state != current) {
            choices.append(state);
        }
    }
    if (choices.isEmpty()) {
        choices = BASE_STATES;
    }
    std::uniform_int_distribution<qsizetype> distribution(0, choices.size() - 1);
    return choices.at(distribution(rng));
}

MoodController::MoodController(const Config& config, QObject* parent,
                               std::unique_ptr<std::mt19937> rng)
    : QObject(parent),
      config_(config),
      rng_(rng ? std::move(*rng) : std::mt19937(std::random_device{}())) {
    moodTimer_ = new QTimer(this);
    moodTimer_->setSingleShot(true);
    connect(moodTimer_, &QTimer::timeout, this, &MoodController::advanceMood);

    pinkTimer_ = new QTimer(this);
    pinkTimer_->setSingleShot(true);
    connect(pinkTimer_, &QTimer::timeout, this, &MoodController::endPink);
}

void MoodController::start() {
    if (running_) {
        return;
    }
    running_ = true;
    std::uniform_int_distribution<qsizetype> distribution(0, BASE_STATES.size() - 1);
    state_ = BASE_STATES.at(distribution(rng_));
    emitState();
    if (!paused_) {
        scheduleMood();
    }
}

void MoodController::stop() {
    running_ = false;
    moodTimer_->stop();
    pinkTimer_->stop();
}

void MoodController::setPaused(bool paused) {
    if (paused == paused_) {
        return;
    }
    paused_ = paused;
    if (paused) {
        moodTimer_->stop();
        pinkTimer_->stop();
    } else if (running_) {
        if (pink_) {
            endPink();
        } else {
            scheduleMood();
        }
    }
}

void MoodController::applyConfig(const Config& config) {
    config_ = config;
}

void MoodController::triggerPink() {
    if (!running_) {
        return;
    }
    pink_ = true;
    moodTimer_->stop();
    emitState();
    pinkTimer_->start(std::max(1, static_cast<int>(config_.pink_duration_s * 1000)));
}

void MoodController::endPink() {
    pink_ = false;
    pinkTimer_->stop();
    emitState();
    if (running_ && !paused_) {
        scheduleMood();
    }
}

void MoodController::advanceMood() {
    if (!running_ || paused_ || pink_) {
        return;
    }
    state_ = pickMood(state_, rng_);
    emitState();
    scheduleMood();
}

void MoodController::scheduleMood() {
    std::uniform_real_distribution<double> distribution(config_.mood_interval_min_s,
                                                        config_.mood_interval_max_s);
    const double delayS = distribution(rng_);
    moodTimer_->start(std::max(250, static_cast<int>(delayS * 1000)));
}

void MoodController::emitState() {
    emit stateChanged(state());
}

}  // namespace fella
