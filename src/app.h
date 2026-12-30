#pragma once

#include <QObject>
#include <QString>
#include <QSystemTrayIcon>

#include <memory>
#include <optional>

#include "assets.h"
#include "behavior/clicks.h"
#include "behavior/mood.h"
#include "behavior/perimeter.h"
#include "behavior/wander.h"
#include "config.h"
#include "pet_window.h"
#include "tracking/base.h"

class QAction;
class QApplication;
class QMenu;
class QPoint;
class QTimer;

namespace fella {

inline constexpr int PET_GAP_PX = 8;
inline constexpr int EDGE_MARGIN_PX = 4;
inline constexpr int INITIAL_MARGIN_PX = 24;

class FellaApp : public QObject {
    Q_OBJECT

public:
    explicit FellaApp(QApplication* qtApp);
    void shutdown();

public slots:
    void setPaused(bool paused);
    void openSettings();
    void applyConfig(const Config& config);

private slots:
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void showMenu(const QPoint& position);
    void onWindowClicked();
    void onStateChanged(const QString& state);
    void pollWindows();

private:
    void setupMenuAndTray();
    void enterOverlay(const TrackedWindow& target);
    void enterPatrol(const TrackedWindow& target);
    void enterHidden();
    void enterRoam();
    void leaveOverlay();
    std::optional<Track> patrolTrackFor(const TrackedWindow& target);
    std::optional<Rect> screenRectFor(const TrackedWindow& target);
    QPoint clampToScreen(const QPoint& point);
    void placeInitially();
    void hideForFullscreen();
    void showAfterFullscreen();

    QApplication* qtApp_;
    Config config_;
    Assets assets_;
    PetWindow window_;
    ClickCounter clicks_;
    MoodController mood_;
    Wander wander_;
    std::unique_ptr<WindowTracker> tracker_;
    qint64 ownPid_;

    bool paused_ = false;
    bool hiddenForFullscreen_ = false;
    bool shutDown_ = false;

    QTimer* trackTimer_ = nullptr;
    QTimer* overlayTimer_ = nullptr;

    QMenu* menu_ = nullptr;
    QAction* pauseAction_ = nullptr;
    QSystemTrayIcon* tray_ = nullptr;
};

int runFella(int argc, char* argv[]);

}  // namespace fella
