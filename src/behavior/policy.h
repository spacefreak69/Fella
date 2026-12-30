#pragma once

#include "config.h"
#include "tracking/base.h"

namespace fella {

enum class Mode { Roam, Patrol, Overlay, Hide };

Mode decideMode(const Config& config, const std::optional<TrackedWindow>& foreground,
                qint64 ownPid, bool isDoom);

}  // namespace fella
