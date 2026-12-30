#include "win32_tracker.h"

#ifdef Q_OS_WIN

#include "process_name.h"

#include <QDebug>

#include <cmath>
#include <exception>

namespace fella {
namespace {

constexpr int FULLSCREEN_TOLERANCE_PX = 8;

struct EnumContext {
    Win32Tracker* tracker;
    HWND foreground;
    const QStringList* names;
    std::vector<TrackedWindow>* results;
};

BOOL CALLBACK enumWindow(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumContext*>(lParam);
    try {
        const auto info = ctx->tracker->describe(hwnd, ctx->foreground);
        if (info.has_value() && matchesProcess(info->process, *ctx->names)) {
            ctx->results->push_back(*info);
        }
    } catch (const std::exception& exc) {
        qDebug() << "Failed to inspect Win32 window" << exc.what();
    }
    return TRUE;
}

}  // namespace

Win32Tracker::Win32Tracker() = default;

std::vector<TrackedWindow> Win32Tracker::getWindows(const QStringList& processNames) {
    std::vector<TrackedWindow> results;
    if (processNames.isEmpty()) {
        return results;
    }
    const HWND foreground = GetForegroundWindow();
    processCache_.clear();

    EnumContext context{this, foreground, &processNames, &results};
    EnumWindows(&enumWindow, reinterpret_cast<LPARAM>(&context));
    return results;
}

std::optional<TrackedWindow> Win32Tracker::getForegroundWindow() {
    processCache_.clear();
    const HWND hwnd = GetForegroundWindow();
    if (hwnd == nullptr) {
        return std::nullopt;
    }
    try {
        return describe(hwnd, hwnd);
    } catch (const std::exception& exc) {
        qDebug() << "Failed to inspect foreground window:" << exc.what();
        return std::nullopt;
    }
}

std::optional<TrackedWindow> Win32Tracker::describe(HWND hwnd, HWND foreground) {
    if (!IsWindowVisible(hwnd)) {
        return std::nullopt;
    }
    const bool minimized = IsIconic(hwnd) != FALSE;

    RECT rect{};
    if (!GetWindowRect(hwnd, &rect)) {
        return std::nullopt;
    }
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) {
        return std::nullopt;
    }

    TrackedWindow info;
    info.handle = reinterpret_cast<std::intptr_t>(hwnd);
    info.title = windowTitle(hwnd);
    info.process = processName(pid);
    info.x = rect.left;
    info.y = rect.top;
    info.width = width;
    info.height = height;
    info.minimized = minimized;
    info.fullscreen = isFullscreen(hwnd, rect);
    info.foreground = hwnd == foreground;
    info.pid = static_cast<std::int64_t>(pid);
    return info;
}

QString Win32Tracker::windowTitle(HWND hwnd) const {
    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) {
        return {};
    }
    std::wstring buffer(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(hwnd, buffer.data(), length + 1);
    return QString::fromWCharArray(buffer.c_str(), length);
}

QString Win32Tracker::processName(std::int64_t pid) {
    const auto cached = processCache_.constFind(pid);
    if (cached != processCache_.constEnd()) {
        return cached.value();
    }
    const QString name = processNameForPid(pid);
    processCache_.insert(pid, name);
    return name;
}

bool Win32Tracker::isFullscreen(HWND hwnd, const RECT& rect) const {
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor == nullptr) {
        return false;
    }
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) {
        return false;
    }
    const RECT& mon = info.rcMonitor;
    return std::abs(rect.left - mon.left) <= FULLSCREEN_TOLERANCE_PX &&
           std::abs(rect.top - mon.top) <= FULLSCREEN_TOLERANCE_PX &&
           std::abs(rect.right - mon.right) <= FULLSCREEN_TOLERANCE_PX &&
           std::abs(rect.bottom - mon.bottom) <= FULLSCREEN_TOLERANCE_PX;
}

void Win32Tracker::close() {}

}  // namespace fella

#endif  // Q_OS_WIN
