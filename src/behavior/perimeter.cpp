#include "perimeter.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace fella {
namespace {

double clampValue(double value, double low, double high) {
    return std::max(low, std::min(high, value));
}

double distance(double dx, double dy) {
    return std::hypot(dx, dy);
}

double wrapArc(double arc, double length) {
    double result = std::fmod(arc, length);
    if (result < 0.0) {
        result += length;
    }
    return result;
}

}  // namespace

std::pair<double, double> Track::pointAt(double arc) const {
    const double w = width();
    const double h = height();
    const double length = perimeter();
    if (length <= 0.0) {
        return {left, top};
    }
    double position = wrapArc(arc, length);

    if (position < w) {
        return {left + position, top};
    }
    position -= w;
    if (position < h) {
        return {right, top + position};
    }
    position -= h;
    if (position < w) {
        return {right - position, bottom};
    }
    position -= w;
    return {left, bottom - position};
}

std::pair<double, double> Track::nearest(double x, double y) const {
    const double w = width();
    const double h = height();
    const double localX = x - left;
    const double localY = y - top;

    const double topX = clampValue(localX, 0.0, w);
    const double rightY = clampValue(localY, 0.0, h);
    const double bottomX = clampValue(localX, 0.0, w);
    const double leftY = clampValue(localY, 0.0, h);

    struct Candidate {
        double arc;
        double dist;
    };
    const Candidate candidates[] = {
        {topX, distance(localX - topX, localY)},
        {w + rightY, distance(localX - w, localY - rightY)},
        {w + h + (w - bottomX), distance(localX - bottomX, localY - h)},
        {2.0 * w + h + (h - leftY), distance(localX, localY - leftY)},
    };
    const Candidate* best = &candidates[0];
    for (const Candidate& candidate : candidates) {
        if (candidate.dist < best->dist) {
            best = &candidate;
        }
    }
    return {best->arc, best->dist};
}

double Track::advance(double arc, double delta) const {
    const double length = perimeter();
    if (length <= 0.0) {
        return 0.0;
    }
    return wrapArc(arc + delta, length);
}

Track buildPatrolTrack(const Rect& window, double petWidth, double petHeight,
                       const Rect& screen, double gap, double margin) {
    double l = window.left - petWidth - gap;
    double t = window.top - petHeight - gap;
    double r = window.left + window.width + gap;
    double b = window.top + window.height + gap;

    const double minX = screen.left + margin;
    const double minY = screen.top + margin;
    const double maxX = std::max(minX, screen.right() - petWidth - margin);
    const double maxY = std::max(minY, screen.bottom() - petHeight - margin);

    l = clampValue(l, minX, maxX);
    r = clampValue(r, minX, maxX);
    t = clampValue(t, minY, maxY);
    b = clampValue(b, minY, maxY);

    if (r - l < 1.0) {
        const double center = (minX + maxX) / 2.0;
        l = center - 0.5;
        r = center + 0.5;
    }
    if (b - t < 1.0) {
        const double center = (minY + maxY) / 2.0;
        t = center - 0.5;
        b = center + 0.5;
    }
    return Track{l, t, r, b};
}

}  // namespace fella
