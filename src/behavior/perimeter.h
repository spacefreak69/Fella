#pragma once

#include <algorithm>
#include <utility>

namespace fella {

inline constexpr double DEFAULT_GAP_PX = 8.0;
inline constexpr double DEFAULT_MARGIN_PX = 4.0;

struct Rect {
    double left = 0.0;
    double top = 0.0;
    double width = 0.0;
    double height = 0.0;

    double right() const { return left + width; }
    double bottom() const { return top + height; }
    std::pair<double, double> center() const {
        return {left + width / 2.0, top + height / 2.0};
    }

    bool operator==(const Rect&) const = default;
};

struct Track {
    double left = 0.0;
    double top = 0.0;
    double right = 0.0;
    double bottom = 0.0;

    double width() const { return std::max(0.0, right - left); }
    double height() const { return std::max(0.0, bottom - top); }
    double perimeter() const { return 2.0 * (width() + height()); }

    std::pair<double, double> pointAt(double arc) const;
    std::pair<double, double> nearest(double x, double y) const;
    double advance(double arc, double delta) const;

    bool operator==(const Track&) const = default;
};

Track buildPatrolTrack(const Rect& window, double petWidth, double petHeight,
                       const Rect& screen, double gap = DEFAULT_GAP_PX,
                       double margin = DEFAULT_MARGIN_PX);

}  // namespace fella
