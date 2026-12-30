#include "x11_tracker.h"

#ifdef Q_OS_LINUX

#include "process_name.h"

#include <QDebug>
#include <QHash>

#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <cmath>
#include <exception>
#include <set>
#include <stdexcept>

namespace fella {
namespace {

constexpr Atom ANY_PROPERTY_TYPE = 0;
constexpr Bool DONT_DELETE = False;

int ignoreXErrors(Display*, XErrorEvent*) {
    return 0;  // Windows may disappear between property reads; ignore like Python's try/except.
}

}  // namespace

struct X11Tracker::Impl {
    Display* display = nullptr;
    Window root = 0;
    Atom utf8 = 0;
    QHash<QString, Atom> atoms;
    mutable QHash<std::int64_t, QString> processCache;
    int (*previousErrorHandler)(Display*, XErrorEvent*) = nullptr;

    Impl() {
        display = XOpenDisplay(nullptr);
        if (display == nullptr) {
            throw std::runtime_error("Could not open X11 display");
        }
        root = DefaultRootWindow(display);
        utf8 = XInternAtom(display, "UTF8_STRING", False);
        const QStringList names = {
            "_NET_CLIENT_LIST",
            "_NET_ACTIVE_WINDOW",
            "_NET_WM_PID",
            "_NET_WM_STATE",
            "_NET_WM_STATE_HIDDEN",
            "_NET_WM_STATE_FULLSCREEN",
            "_NET_WM_NAME",
        };
        for (const QString& name : names) {
            atoms.insert(name, XInternAtom(display, name.toUtf8().constData(), False));
        }
        previousErrorHandler = XSetErrorHandler(&ignoreXErrors);
    }

    ~Impl() {
        close();
    }

    void close() {
        if (display != nullptr) {
            XSetErrorHandler(previousErrorHandler);
            XCloseDisplay(display);
            display = nullptr;
        }
    }

    std::vector<unsigned long> cardinalProperty(Window window, Atom atom,
                                                unsigned long maxItems = 1024) {
        if (display == nullptr || atom == 0) {
            return {};
        }
        Atom actualType = 0;
        int actualFormat = 0;
        unsigned long itemCount = 0;
        unsigned long remaining = 0;
        unsigned char* data = nullptr;
        const Status status =
            XGetWindowProperty(display, window, atom, 0, static_cast<long>(maxItems), DONT_DELETE,
                               ANY_PROPERTY_TYPE, &actualType, &actualFormat, &itemCount,
                               &remaining, &data);
        if (status != Success || data == nullptr) {
            if (data != nullptr) {
                XFree(data);
            }
            return {};
        }
        std::vector<unsigned long> values;
        if (actualFormat == 32) {
            const auto* words = reinterpret_cast<const unsigned long*>(data);
            values.assign(words, words + itemCount);
        }
        XFree(data);
        return values;
    }

    unsigned long firstCardinal(Window window, Atom atom) {
        const std::vector<unsigned long> values = cardinalProperty(window, atom, 1);
        return values.empty() ? 0 : values.front();
    }

    QString utf8Property(Window window, Atom atom) {
        if (display == nullptr || atom == 0 || utf8 == 0) {
            return {};
        }
        Atom actualType = 0;
        int actualFormat = 0;
        unsigned long itemCount = 0;
        unsigned long remaining = 0;
        unsigned char* data = nullptr;
        const Status status =
            XGetWindowProperty(display, window, atom, 0, 1024, DONT_DELETE, utf8, &actualType,
                               &actualFormat, &itemCount, &remaining, &data);
        if (status != Success || data == nullptr) {
            if (data != nullptr) {
                XFree(data);
            }
            return {};
        }
        QString result;
        if (itemCount > 0) {
            result = QString::fromUtf8(reinterpret_cast<const char*>(data),
                                       static_cast<qsizetype>(itemCount));
        }
        XFree(data);
        return result;
    }

    QString wmName(Window window) {
        if (display == nullptr) {
            return {};
        }
        XTextProperty textProperty{};
        if (XGetWMName(display, window, &textProperty) == 0 || textProperty.value == nullptr) {
            return {};
        }
        QString result;
        if (textProperty.nitems > 0) {
            result = QString::fromLatin1(reinterpret_cast<const char*>(textProperty.value),
                                         static_cast<qsizetype>(textProperty.nitems));
        }
        XFree(textProperty.value);
        return result;
    }

    QString processName(std::int64_t pid) {
        const auto cached = processCache.constFind(pid);
        if (cached != processCache.constEnd()) {
            return cached.value();
        }
        const QString name = processNameForPid(pid);
        processCache.insert(pid, name);
        return name;
    }

    std::optional<TrackedWindow> describe(Window window, Window active) {
        if (display == nullptr || window == 0) {
            return std::nullopt;
        }
        Window rootReturn = 0;
        int x = 0;
        int y = 0;
        unsigned int width = 0;
        unsigned int height = 0;
        unsigned int borderWidth = 0;
        unsigned int depth = 0;
        if (XGetGeometry(display, window, &rootReturn, &x, &y, &width, &height, &borderWidth,
                         &depth) == 0 ||
            width == 0 || height == 0) {
            return std::nullopt;
        }
        int absX = 0;
        int absY = 0;
        Window childReturn = 0;
        if (XTranslateCoordinates(display, window, root, 0, 0, &absX, &absY, &childReturn) == 0) {
            return std::nullopt;
        }

        const unsigned long pidValue = firstCardinal(window, atoms.value("_NET_WM_PID"));
        const std::vector<unsigned long> states =
            cardinalProperty(window, atoms.value("_NET_WM_STATE"), 64);
        const std::set<unsigned long> stateSet(states.begin(), states.end());

        TrackedWindow info;
        info.handle = static_cast<std::intptr_t>(window);
        info.title = utf8Property(window, atoms.value("_NET_WM_NAME"));
        if (info.title.isEmpty()) {
            info.title = wmName(window);
        }
        info.process = pidValue != 0 ? processName(static_cast<std::int64_t>(pidValue)) : QString();
        info.x = absX;
        info.y = absY;
        info.width = static_cast<int>(width);
        info.height = static_cast<int>(height);
        info.minimized = stateSet.contains(atoms.value("_NET_WM_STATE_HIDDEN"));
        info.fullscreen = stateSet.contains(atoms.value("_NET_WM_STATE_FULLSCREEN"));
        info.foreground = window == active;
        if (pidValue != 0) {
            info.pid = static_cast<std::int64_t>(pidValue);
        }
        return info;
    }
};

X11Tracker::X11Tracker() : impl_(std::make_unique<Impl>()) {}

X11Tracker::~X11Tracker() = default;

std::vector<TrackedWindow> X11Tracker::getWindows(const QStringList& processNames) {
    impl_->processCache.clear();
    if (processNames.isEmpty() || impl_->display == nullptr) {
        return {};
    }
    std::vector<TrackedWindow> results;
    const Window active = impl_->firstCardinal(impl_->root, impl_->atoms.value("_NET_ACTIVE_WINDOW"));
    for (unsigned long id : impl_->cardinalProperty(impl_->root,
                                                    impl_->atoms.value("_NET_CLIENT_LIST"))) {
        try {
            const auto info = impl_->describe(static_cast<Window>(id), active);
            if (info.has_value() && matchesProcess(info->process, processNames)) {
                results.push_back(*info);
            }
        } catch (const std::exception& exc) {
            qDebug() << "Failed to inspect X11 window" << id << exc.what();
        }
    }
    return results;
}

std::optional<TrackedWindow> X11Tracker::getForegroundWindow() {
    impl_->processCache.clear();
    if (impl_->display == nullptr) {
        return std::nullopt;
    }
    const Window active = impl_->firstCardinal(impl_->root, impl_->atoms.value("_NET_ACTIVE_WINDOW"));
    if (active == 0) {
        return std::nullopt;
    }
    try {
        return impl_->describe(active, active);
    } catch (const std::exception& exc) {
        qDebug() << "Failed to inspect active X11 window:" << exc.what();
        return std::nullopt;
    }
}

void X11Tracker::close() {
    impl_->close();
}

}  // namespace fella

#endif  // Q_OS_LINUX
