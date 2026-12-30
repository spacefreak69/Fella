#include "policy.h"

namespace fella {

Mode decideMode(const Config& config, const std::optional<TrackedWindow>& foreground,
                qint64 ownPid, bool isDoom) {
    if (!foreground.has_value()) {
        return Mode::Roam;
    }
    if (foreground->pid.has_value() && *foreground->pid == ownPid) {
        return Mode::Roam;
    }
    if (config.fullscreen_overlay && foreground->fullscreen && !foreground->minimized) {
        return Mode::Overlay;
    }
    if (config.seek_doom && isDoom && !foreground->minimized) {
        return foreground->fullscreen ? Mode::Hide : Mode::Patrol;
    }
    return Mode::Roam;
}

}  // namespace fella
