#pragma once

#include "base.h"

#include <memory>

namespace fella {

std::unique_ptr<WindowTracker> createTracker();

}  // namespace fella
