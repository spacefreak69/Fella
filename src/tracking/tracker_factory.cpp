#include "tracker_factory.h"

#include "win32_tracker.h"
#include "x11_tracker.h"

#include <QDebug>

#include <cstdlib>
#include <exception>

namespace fella {

std::unique_ptr<WindowTracker> createTracker() {
#ifdef Q_OS_WIN
    try {
        return std::make_unique<Win32Tracker>();
    } catch (const std::exception& exc) {
        qWarning() << "Win32 window tracking unavailable:" << exc.what();
        return std::make_unique<NullTracker>();
    }
#elif defined(Q_OS_LINUX)
    const QByteArray display = qgetenv("DISPLAY");
    if (display.isEmpty()) {
        qWarning() << "No DISPLAY found; window tracking is disabled (Wayland is not supported).";
        return std::make_unique<NullTracker>();
    }
    const QByteArray session = qgetenv("XDG_SESSION_TYPE");
    if (session.toLower() == "wayland") {
        qWarning() << "Wayland session: only XWayland clients are visible to the tracker; "
                      "native Wayland games cannot be found.";
    }
    try {
        return std::make_unique<X11Tracker>();
    } catch (const std::exception& exc) {
        qWarning() << "X11 window tracking unavailable:" << exc.what();
        return std::make_unique<NullTracker>();
    }
#else
    return std::make_unique<NullTracker>();
#endif
}

}  // namespace fella
