#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace fella {

struct TrackedWindow {
    std::intptr_t handle = 0;
    QString title;
    QString process;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool minimized = false;
    bool fullscreen = false;
    bool foreground = false;
    std::optional<qint64> pid;

    std::pair<double, double> center() const {
        return {x + width / 2.0, y + height / 2.0};
    }
};

class WindowTracker {
public:
    virtual ~WindowTracker() = default;
    virtual std::vector<TrackedWindow> getWindows(const QStringList& processNames) = 0;
    virtual std::optional<TrackedWindow> getForegroundWindow() = 0;
    virtual void close() = 0;
};

class NullTracker : public WindowTracker {
public:
    std::vector<TrackedWindow> getWindows(const QStringList& processNames) override;
    std::optional<TrackedWindow> getForegroundWindow() override;
    void close() override;
};

QString processStem(const QString& name);
bool matchesProcess(const QString& process, const QStringList& processNames);

}  // namespace fella
