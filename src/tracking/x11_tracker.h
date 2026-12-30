#pragma once

#include "base.h"

#ifdef Q_OS_LINUX

#include <memory>

namespace fella {

// PIMPL keeps <X11/Xlib.h> (which defines macros like None) out of headers that
// also include Qt headers.
class X11Tracker : public WindowTracker {
public:
    X11Tracker();
    ~X11Tracker() override;

    std::vector<TrackedWindow> getWindows(const QStringList& processNames) override;
    std::optional<TrackedWindow> getForegroundWindow() override;
    void close() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace fella

#endif  // Q_OS_LINUX
