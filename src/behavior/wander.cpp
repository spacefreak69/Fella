#include "wander.h"

#include "pet_window.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWidget>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace fella {
namespace {

double steadySeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

}  // namespace

int chooseScreenIndex(const std::vector<double>& areas, std::mt19937& rng) {
    double total = 0.0;
    for (double area : areas) {
        total += std::max(0.0, area);
    }
    if (total <= 0.0 || areas.empty()) {
        return 0;
    }
    std::uniform_real_distribution<double> distribution(0.0, total);
    const double threshold = distribution(rng);
    double accumulated = 0.0;
    for (std::size_t index = 0; index < areas.size(); ++index) {
        accumulated += std::max(0.0, areas[index]);
        if (threshold <= accumulated) {
            return static_cast<int>(index);
        }
    }
    return static_cast<int>(areas.size()) - 1;
}

std::pair<double, double> choosePointInRect(const Rect& rect, double width, double height,
                                            std::mt19937& rng, double margin) {
    const double minX = rect.left + margin;
    const double minY = rect.top + margin;
    const double maxX = std::max(minX, rect.right() - width - margin);
    const double maxY = std::max(minY, rect.bottom() - height - margin);
    std::uniform_real_distribution<double> distX(minX, maxX);
    std::uniform_real_distribution<double> distY(minY, maxY);
    return {distX(rng), distY(rng)};
}

std::pair<double, double> clampPointToRect(double x, double y, double width, double height,
                                           const Rect& rect, double margin) {
    const double minX = rect.left + margin;
    const double minY = rect.top + margin;
    const double maxX = std::max(minX, rect.right() - width - margin);
    const double maxY = std::max(minY, rect.bottom() - height - margin);
    return {std::min(std::max(x, minX), maxX), std::min(std::max(y, minY), maxY)};
}

Wander::Wander(PetWindow* window, const Config& config, QObject* parent,
               std::unique_ptr<std::mt19937> rng, std::function<double()> clock)
    : QObject(parent),
      window_(window),
      config_(config),
      rng_(rng ? std::move(*rng) : std::mt19937(std::random_device{}())),
      clock_(clock ? std::move(clock) : std::function<double()>(steadySeconds)) {
    if (window_) {
        pos_ = QPointF(window_->pos());
        connect(window_, &PetWindow::dragStarted, this, &Wander::onDragStarted);
        connect(window_, &PetWindow::dragFinished, this, &Wander::onDragFinished);
    }

    timer_ = new QTimer(this);
    timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_, &QTimer::timeout, this, &Wander::tick);
}

int Wander::intervalMs() const {
    return std::max(1, static_cast<int>(std::round(1000.0 / std::max(1, config_.fps))));
}

void Wander::start() {
    if (running_) {
        return;
    }
    running_ = true;
    syncWindowPosition();
    lastTick_ = clock_();
    if (!paused_) {
        timer_->start(intervalMs());
    }
}

void Wander::stop() {
    running_ = false;
    timer_->stop();
}

void Wander::setPaused(bool paused) {
    if (paused == paused_) {
        return;
    }
    paused_ = paused;
    if (paused) {
        timer_->stop();
    } else if (running_) {
        lastTick_ = clock_();
        timer_->start(intervalMs());
    }
}

void Wander::applyConfig(const Config& config) {
    config_ = config;
    if (roamBounds_.has_value()) {
        clampPositionIntoBounds();
    }
    if (running_ && !paused_) {
        timer_->start(intervalMs());
    }
}

void Wander::setPatrolTrack(const std::optional<Track>& track) {
    if (track == patrolTrack_) {
        return;
    }
    if (!track.has_value()) {
        const bool hadPatrol = patrolTrack_.has_value();
        patrolTrack_ = std::nullopt;
        patrolApproaching_ = false;
        if (hadPatrol) {
            target_ = std::nullopt;
            idleUntil_ = 0.0;
        }
        return;
    }

    roamBounds_ = std::nullopt;
    if (!patrolTrack_.has_value()) {
        std::uniform_int_distribution<int> direction(0, 1);
        patrolDirection_ = direction(rng_) == 0 ? -1 : 1;
    }
    patrolTrack_ = track;
    patrolArc_ = track->nearest(pos_.x(), pos_.y()).first;
    patrolApproaching_ = true;
    target_ = std::nullopt;
    idleUntil_ = 0.0;
}

void Wander::setRoamBounds(const std::optional<Rect>& bounds) {
    if (bounds == roamBounds_) {
        return;
    }
    const bool hadBounds = roamBounds_.has_value();
    roamBounds_ = bounds;

    if (!bounds.has_value()) {
        if (hadBounds) {
            target_ = std::nullopt;
            idleUntil_ = 0.0;
        }
        return;
    }

    patrolTrack_ = std::nullopt;
    patrolApproaching_ = false;
    target_ = std::nullopt;
    idleUntil_ = 0.0;
    clampPositionIntoBounds();
}

void Wander::syncPosition() {
    syncWindowPosition();
}

void Wander::syncWindowPosition() {
    if (window_) {
        pos_ = QPointF(window_->pos());
    }
}

void Wander::onDragStarted() {
    syncWindowPosition();
    target_ = std::nullopt;
    idleUntil_ = 0.0;
}

void Wander::onDragFinished() {
    syncWindowPosition();
    target_ = std::nullopt;
    idleUntil_ = 0.0;
    if (patrolTrack_.has_value()) {
        patrolArc_ = patrolTrack_->nearest(pos_.x(), pos_.y()).first;
        patrolApproaching_ = true;
    } else if (roamBounds_.has_value()) {
        clampPositionIntoBounds();
    }
}

void Wander::tick() {
    if (!window_) {
        return;
    }
    const double now = clock_();
    if (!lastTick_.has_value()) {
        lastTick_ = now;
        return;
    }
    const double dt = std::min(std::max(now - *lastTick_, 0.0), MAX_FRAME_DT_S);
    lastTick_ = now;

    if (window_->isDragging()) {
        syncWindowPosition();
        target_ = std::nullopt;
        return;
    }

    if (patrolTrack_.has_value()) {
        tickPatrol(dt);
        return;
    }

    if (!target_.has_value()) {
        if (now < idleUntil_) {
            return;
        }
        target_ = pickTarget();
        if (!target_.has_value()) {
            return;
        }
    }

    const QPointF delta = *target_ - pos_;
    const double distance = std::hypot(delta.x(), delta.y());
    const double step = config_.wander_speed_px_s * dt;

    if (distance <= step || distance == 0.0) {
        pos_ = *target_;
        applyPosition();
        target_ = std::nullopt;
        std::uniform_real_distribution<double> idle(config_.idle_min_s, config_.idle_max_s);
        idleUntil_ = now + idle(rng_);
        return;
    }

    const double ratio = step / distance;
    pos_ += QPointF(delta.x() * ratio, delta.y() * ratio);
    applyPosition();
}

void Wander::tickPatrol(double dt) {
    if (!patrolTrack_.has_value()) {
        return;
    }
    const Track& track = *patrolTrack_;
    if (patrolApproaching_) {
        const auto [targetX, targetY] = track.pointAt(patrolArc_);
        const double deltaX = targetX - pos_.x();
        const double deltaY = targetY - pos_.y();
        const double distance = std::hypot(deltaX, deltaY);
        const double step = config_.wander_speed_px_s * dt;
        if (distance <= step || distance == 0.0) {
            pos_ = QPointF(targetX, targetY);
            applyPosition();
            patrolApproaching_ = false;
            return;
        }
        const double ratio = step / distance;
        pos_ += QPointF(deltaX * ratio, deltaY * ratio);
        applyPosition();
        return;
    }

    const double delta = config_.wander_speed_px_s * dt * patrolDirection_;
    patrolArc_ = track.advance(patrolArc_, delta);
    const auto [targetX, targetY] = track.pointAt(patrolArc_);
    pos_ = QPointF(targetX, targetY);
    applyPosition();
}

std::optional<QPointF> Wander::pickTarget() {
    if (!window_) {
        return std::nullopt;
    }
    const double width = window_->width();
    const double height = window_->height();

    if (roamBounds_.has_value()) {
        const auto [x, y] = choosePointInRect(*roamBounds_, width, height, rng_);
        return QPointF(x, y);
    }

    const QList<QScreen*> screens = QGuiApplication::screens();
    if (screens.isEmpty()) {
        return std::nullopt;
    }
    std::vector<double> areas;
    std::vector<QRect> geometries;
    for (QScreen* screen : screens) {
        const QRect geometry = screen->availableGeometry();
        geometries.push_back(geometry);
        areas.push_back(static_cast<double>(std::max(1, geometry.width() * geometry.height())));
    }
    const QRect& geo = geometries.at(chooseScreenIndex(areas, rng_));
    const Rect bounds{static_cast<double>(geo.left()), static_cast<double>(geo.top()),
                      static_cast<double>(geo.width()), static_cast<double>(geo.height())};
    const auto [x, y] = choosePointInRect(bounds, width, height, rng_);
    return QPointF(x, y);
}

void Wander::clampPositionIntoBounds() {
    if (!roamBounds_.has_value() || !window_) {
        return;
    }
    const auto [x, y] = clampPointToRect(pos_.x(), pos_.y(), window_->width(),
                                         window_->height(), *roamBounds_);
    if (x == pos_.x() && y == pos_.y()) {
        return;
    }
    pos_ = QPointF(x, y);
    applyPosition();
}

void Wander::applyPosition() {
    if (window_) {
        window_->move(static_cast<int>(std::nearbyint(pos_.x())),
                      static_cast<int>(std::nearbyint(pos_.y())));
    }
}

}  // namespace fella
