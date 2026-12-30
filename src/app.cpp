#include "app.h"

#include "behavior/policy.h"
#include "logging.h"
#include "tracking/tracker_factory.h"
#include "ui/settings_dialog.h"

#include <QAction>
#include <QApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <exception>

namespace fella {

FellaApp::FellaApp(QApplication* qtApp)
    : qtApp_(qtApp),
      config_(loadConfig()),
      assets_(colorsDir(), config_.scale),
      window_(assets_, config_.always_on_top),
      clicks_(config_.clicks_for_pink, config_.click_window_s),
      mood_(config_, this),
      wander_(&window_, config_, this),
      tracker_(createTracker()),
      ownPid_(QCoreApplication::applicationPid()) {
    qtApp_->setQuitOnLastWindowClosed(false);

    connect(&window_, &PetWindow::clicked, this, &FellaApp::onWindowClicked);
    window_.setContextMenuPolicy(Qt::CustomContextMenu);
    connect(&window_, &QWidget::customContextMenuRequested, this, &FellaApp::showMenu);
    connect(&mood_, &MoodController::stateChanged, this, &FellaApp::onStateChanged);

    trackTimer_ = new QTimer(this);
    trackTimer_->setInterval(static_cast<int>(config_.tracker_poll_interval_s * 1000));
    connect(trackTimer_, &QTimer::timeout, this, &FellaApp::pollWindows);

    overlayTimer_ = new QTimer(this);
    overlayTimer_->setInterval(1000);
    connect(overlayTimer_, &QTimer::timeout, &window_, &PetWindow::ensureOnTop);

    setupMenuAndTray();

    placeInitially();
    window_.show();
    window_.raise();

    mood_.start();
    wander_.start();
    trackTimer_->start();
    pollWindows();
}

void FellaApp::setupMenuAndTray() {
    menu_ = new QMenu();
    QAction* settingsAction = new QAction("Settings...", this);
    connect(settingsAction, &QAction::triggered, this, &FellaApp::openSettings);

    pauseAction_ = new QAction("Pause", this);
    pauseAction_->setCheckable(true);
    connect(pauseAction_, &QAction::toggled, this, &FellaApp::setPaused);

    QAction* quitAction = new QAction("Quit", this);
    connect(quitAction, &QAction::triggered, qtApp_, &QApplication::quit);

    menu_->addAction(settingsAction);
    menu_->addAction(pauseAction_);
    menu_->addSeparator();
    menu_->addAction(quitAction);

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qWarning() << "System tray is not available; right-click fella for the menu.";
        return;
    }
    tray_ = new QSystemTrayIcon(QIcon(assets_.pixmap(mood_.state())), this);
    tray_->setToolTip(APP_NAME);
    tray_->setContextMenu(menu_);
    connect(tray_, &QSystemTrayIcon::activated, this, &FellaApp::onTrayActivated);
    tray_->show();
}

void FellaApp::onTrayActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::DoubleClick) {
        openSettings();
    }
}

void FellaApp::showMenu(const QPoint& position) {
    menu_->popup(window_.mapToGlobal(position));
}

void FellaApp::onWindowClicked() {
    if (clicks_.registerClick()) {
        mood_.triggerPink();
    }
}

void FellaApp::onStateChanged(const QString& state) {
    window_.setState(state);
    if (tray_ != nullptr) {
        tray_->setIcon(QIcon(assets_.pixmap(state)));
    }
}

void FellaApp::setPaused(bool paused) {
    if (paused == paused_) {
        return;
    }
    paused_ = paused;
    wander_.setPaused(paused);
    mood_.setPaused(paused);
    if (pauseAction_ != nullptr && pauseAction_->isChecked() != paused) {
        pauseAction_->setChecked(paused);
    }
    if (paused) {
        leaveOverlay();
        wander_.setPatrolTrack(std::nullopt);
        wander_.setRoamBounds(std::nullopt);
        showAfterFullscreen();
    } else {
        pollWindows();
    }
}

void FellaApp::openSettings() {
    SettingsDialog dialog(config_);
    if (dialog.exec() == QDialog::Accepted) {
        applyConfig(dialog.resultConfig());
    }
}

void FellaApp::applyConfig(const Config& config) {
    try {
        saveConfig(config);
    } catch (const std::exception& exc) {
        qWarning() << "Could not save config:" << exc.what();
    }
    config_ = config;

    clicks_.configure(config_.clicks_for_pink, config_.click_window_s);
    assets_.setScale(config_.scale);
    window_.refreshAssets();
    const bool wasHidden = hiddenForFullscreen_;
    window_.setAlwaysOnTop(config_.always_on_top);
    if (wasHidden) {
        window_.hide();
    }
    window_.move(clampToScreen(window_.pos()));
    wander_.syncPosition();

    mood_.applyConfig(config_);
    wander_.applyConfig(config_);
    trackTimer_->setInterval(static_cast<int>(config_.tracker_poll_interval_s * 1000));
    pollWindows();
}

void FellaApp::pollWindows() {
    if (paused_ || (!config_.seek_doom && !config_.fullscreen_overlay)) {
        enterRoam();
        return;
    }
    std::optional<TrackedWindow> foreground;
    try {
        foreground = tracker_->getForegroundWindow();
    } catch (const std::exception& exc) {
        qWarning() << "Foreground window scan failed:" << exc.what();
        foreground = std::nullopt;
    }

    const bool isDoom = foreground.has_value() &&
                        matchesProcess(foreground->process, config_.doom_processes);
    const Mode mode = decideMode(config_, foreground, ownPid_, isDoom);

    if (mode == Mode::Overlay && foreground.has_value()) {
        enterOverlay(*foreground);
    } else if (mode == Mode::Patrol && foreground.has_value()) {
        enterPatrol(*foreground);
    } else if (mode == Mode::Hide) {
        enterHidden();
    } else {
        enterRoam();
    }
}

void FellaApp::enterOverlay(const TrackedWindow& target) {
    showAfterFullscreen();
    window_.setOverlayMode(true);
    wander_.setPatrolTrack(std::nullopt);
    wander_.setRoamBounds(Rect{static_cast<double>(target.x), static_cast<double>(target.y),
                               static_cast<double>(target.width),
                               static_cast<double>(target.height)});
    window_.ensureOnTop();
    if (!overlayTimer_->isActive()) {
        overlayTimer_->start();
    }
    qDebug() << "Overlaying fullscreen window" << target.title;
}

void FellaApp::enterPatrol(const TrackedWindow& target) {
    leaveOverlay();
    showAfterFullscreen();
    wander_.setRoamBounds(std::nullopt);
    wander_.setPatrolTrack(patrolTrackFor(target));
    qDebug() << "Patrolling window" << target.title;
}

void FellaApp::enterHidden() {
    leaveOverlay();
    wander_.setPatrolTrack(std::nullopt);
    wander_.setRoamBounds(std::nullopt);
    hideForFullscreen();
}

void FellaApp::enterRoam() {
    leaveOverlay();
    wander_.setPatrolTrack(std::nullopt);
    wander_.setRoamBounds(std::nullopt);
    showAfterFullscreen();
}

void FellaApp::leaveOverlay() {
    overlayTimer_->stop();
    if (window_.overlayMode()) {
        window_.setOverlayMode(false);
    }
}

std::optional<Track> FellaApp::patrolTrackFor(const TrackedWindow& target) {
    const auto screenRect = screenRectFor(target);
    if (!screenRect.has_value()) {
        return std::nullopt;
    }
    const Rect windowRect{static_cast<double>(target.x), static_cast<double>(target.y),
                          static_cast<double>(target.width),
                          static_cast<double>(target.height)};
    return buildPatrolTrack(windowRect, window_.width(), window_.height(), *screenRect,
                            PET_GAP_PX, EDGE_MARGIN_PX);
}

std::optional<Rect> FellaApp::screenRectFor(const TrackedWindow& target) {
    QScreen* screen =
        QGuiApplication::screenAt(QPoint(target.x + target.width / 2, target.y + target.height / 2));
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen == nullptr) {
        return std::nullopt;
    }
    const QRect geometry = screen->availableGeometry();
    return Rect{static_cast<double>(geometry.left()), static_cast<double>(geometry.top()),
                static_cast<double>(geometry.width()),
                static_cast<double>(geometry.height())};
}

QPoint FellaApp::clampToScreen(const QPoint& point) {
    const QList<QScreen*> screens = QGuiApplication::screens();
    if (screens.isEmpty()) {
        return point;
    }
    const int width = window_.width();
    const int height = window_.height();
    const QPoint probe(point.x() + width / 2, point.y() + height / 2);
    QScreen* screen = QGuiApplication::screenAt(probe);
    if (screen == nullptr) {
        const QPointF probeF(probe);
        auto distance = [&probeF](QScreen* candidate) {
            const QPointF center = candidate->geometry().center();
            const double dx = center.x() - probeF.x();
            const double dy = center.y() - probeF.y();
            return dx * dx + dy * dy;
        };
        screen = *std::min_element(screens.begin(), screens.end(),
                                   [&distance](QScreen* a, QScreen* b) {
                                       return distance(a) < distance(b);
                                   });
    }
    const QRect geometry = screen->availableGeometry();
    const int minX = geometry.left() + EDGE_MARGIN_PX;
    const int minY = geometry.top() + EDGE_MARGIN_PX;
    const int maxX = geometry.left() + geometry.width() - width - EDGE_MARGIN_PX;
    const int maxY = geometry.top() + geometry.height() - height - EDGE_MARGIN_PX;
    const int x = std::min(std::max(point.x(), minX), std::max(maxX, minX));
    const int y = std::min(std::max(point.y(), minY), std::max(maxY, minY));
    return QPoint(x, y);
}

void FellaApp::placeInitially() {
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen == nullptr) {
        return;
    }
    const QRect geometry = screen->availableGeometry();
    window_.move(geometry.left() + geometry.width() - window_.width() - INITIAL_MARGIN_PX,
                 geometry.top() + geometry.height() - window_.height() - INITIAL_MARGIN_PX);
}

void FellaApp::hideForFullscreen() {
    if (window_.isVisible()) {
        window_.hide();
        hiddenForFullscreen_ = true;
    }
}

void FellaApp::showAfterFullscreen() {
    if (hiddenForFullscreen_) {
        hiddenForFullscreen_ = false;
        window_.show();
        window_.raise();
    }
}

void FellaApp::shutdown() {
    if (shutDown_) {
        return;
    }
    shutDown_ = true;
    trackTimer_->stop();
    overlayTimer_->stop();
    wander_.stop();
    mood_.stop();
    try {
        tracker_->close();
    } catch (const std::exception&) {
        // Best-effort cleanup.
    }
    if (tray_ != nullptr) {
        tray_->hide();
    }
}

int runFella(int argc, char* argv[]) {
    // Set the app name before setupLogging() so QStandardPaths resolves to
    // <appName> directories even before QApplication is constructed.
    QCoreApplication::setApplicationName(APP_NAME);
    setupLogging();
    QApplication app(argc, argv);
    app.setApplicationDisplayName(APP_NAME);
#ifdef Q_OS_LINUX
    if (app.platformName() == "wayland") {
        qWarning() << "Qt is running on Wayland, where windows cannot position themselves. "
                      "Use QT_QPA_PLATFORM=xcb (XWayland) for roaming to work.";
    }
#endif
    std::unique_ptr<FellaApp> controller;
    try {
        controller = std::make_unique<FellaApp>(&app);
    } catch (const AssetsError& exc) {
        qCritical() << exc.what();
        QMessageBox::critical(nullptr, APP_NAME, QString::fromStdString(exc.what()));
        return 1;
    } catch (const std::exception& exc) {
        qCritical() << "fella failed to start:" << exc.what();
        QMessageBox::critical(nullptr, APP_NAME,
                              "fella failed to start. Check the log for details.");
        return 1;
    }
    const int result = app.exec();
    controller->shutdown();
    return result;
}

}  // namespace fella
