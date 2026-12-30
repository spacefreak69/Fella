#include "base.h"

namespace fella {

std::vector<TrackedWindow> NullTracker::getWindows(const QStringList& processNames) {
    Q_UNUSED(processNames);
    return {};
}

std::optional<TrackedWindow> NullTracker::getForegroundWindow() {
    return std::nullopt;
}

void NullTracker::close() {}

QString processStem(const QString& name) {
    QString normalized = name;
    normalized.replace('\\', '/');
    const qsizetype slash = normalized.lastIndexOf('/');
    QString stem = slash >= 0 ? normalized.mid(slash + 1) : normalized;
    stem = stem.toLower();
    if (stem.endsWith(".exe")) {
        stem.chop(4);
    }
    return stem;
}

bool matchesProcess(const QString& process, const QStringList& processNames) {
    const QString stem = processStem(process);
    if (stem.isEmpty()) {
        return false;
    }
    for (const QString& candidate : processNames) {
        if (stem == processStem(candidate)) {
            return true;
        }
    }
    return false;
}

}  // namespace fella
