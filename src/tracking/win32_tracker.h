#pragma once

#include "base.h"

#ifdef Q_OS_WIN

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <QHash>

namespace fella {

class Win32Tracker : public WindowTracker {
public:
    Win32Tracker();
    ~Win32Tracker() override = default;

    std::vector<TrackedWindow> getWindows(const QStringList& processNames) override;
    std::optional<TrackedWindow> getForegroundWindow() override;
    void close() override;
    std::optional<TrackedWindow> describe(HWND hwnd, HWND foreground);

private:
    QString windowTitle(HWND hwnd) const;
    QString processName(std::int64_t pid);
    bool isFullscreen(HWND hwnd, const RECT& rect) const;

    mutable QHash<std::int64_t, QString> processCache_;
};

}  // namespace fella

#endif  // Q_OS_WIN
