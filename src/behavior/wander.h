#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <vector>

#include "config.h"
#include "perimeter.h"

namespace fella {

class PetWindow;

inline constexpr double SCREEN_MARGIN_PX = 6.0;
inline constexpr double MAX_FRAME_DT_S = 0.25;

int chooseScreenIndex(const std::vector<double>& areas, std::mt19937& rng);
std::pair<double, double> choosePointInRect(const Rect& rect, double width, double height,
                                            std::mt19937& rng,
                                            double margin = SCREEN_MARGIN_PX);
std::pair<double, double> clampPointToRect(double x, double y, double width, double height,
                                           const Rect& rect,
                                           double margin = SCREEN_MARGIN_PX);

class Wander : public QObject {
    Q_OBJECT

public:
    explicit Wander(PetWindow* window, const Config& config, QObject* parent = nullptr,
                    std::unique_ptr<std::mt19937> rng = nullptr,
                    std::function<double()> clock = {});

    bool isPaused() const { return paused_; }
    std::optional<Rect> roamBounds() const { return roamBounds_; }
    std::optional<Track> patrolTrack() const { return patrolTrack_; }

public slots:
    void start();
    void stop();
    void setPaused(bool paused);
    void applyConfig(const Config& config);
    void setPatrolTrack(const std::optional<Track>& track);
    void setRoamBounds(const std::optional<Rect>& bounds);
    void syncPosition();

    // Advances one frame; called by the timer and directly by deterministic tests.
    void tick();

private slots:
    void onDragStarted();
    void onDragFinished();

private:
    int intervalMs() const;
    void syncWindowPosition();
    void tickPatrol(double dt);
    std::optional<QPointF> pickTarget();
    void clampPositionIntoBounds();
    void applyPosition();

    QPointer<PetWindow> window_;
    Config config_;
    std::mt19937 rng_;
    std::function<double()> clock_;
    QPointF pos_;
    std::optional<QPointF> target_;
    double idleUntil_ = 0.0;
    std::optional<double> lastTick_;
    bool running_ = false;
    bool paused_ = false;

    std::optional<Rect> roamBounds_;
    std::optional<Track> patrolTrack_;
    double patrolArc_ = 0.0;
    int patrolDirection_ = 1;
    bool patrolApproaching_ = false;

    QTimer* timer_ = nullptr;
};

}  // namespace fella
