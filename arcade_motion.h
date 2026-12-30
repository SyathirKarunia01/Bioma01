#pragma once
#include <cfloat>
#include <limits>

namespace ArcadeMotion {
constexpr bool finite(float v) { return v >= -FLT_MAX && v <= FLT_MAX; }
constexpr float invalid = std::numeric_limits<float>::quiet_NaN();

// Widen intermediates: even the difference between opposite extreme floats fits.
constexpr float approachBy(float value, float goal, double step) {
    if (!finite(value) || !finite(goal) || !(step >= 0 && step <= DBL_MAX)) return invalid;
    if (step == 0) return value;
    if (value == goal) return goal;
    if (step > 2.0 * double(FLT_MAX)) return goal;
    // Clamp the candidate before narrowing. Comparing with a rounded distance
    // can incorrectly snap to a small goal when starting near FLT_MAX.
    if (value < goal) {
        const double next = double(value) + step;
        return next >= goal ? goal : float(next);
    }
    const double next = double(value) - step;
    return next <= goal ? goal : float(next);
}
constexpr float approach(float value, float goal, float step) {
    return approachBy(value, goal, step);
}
constexpr float approachTimed(float value, float goal, float speed, float seconds) {
    if (!finite(speed) || speed < 0 || !finite(seconds) || seconds < 0) return invalid;
    return approachBy(value, goal, double(speed) * (seconds > .05f ? .05f : seconds));
}

struct Crossing { bool hit; float y; double t; };
constexpr Crossing intersectVertical(float x, float y, float nx, float ny, float plane) {
    if (!finite(x) || !finite(y) || !finite(nx) || !finite(ny) || !finite(plane) || x == nx)
        return {false, invalid, 0}; // Parallel or collinear: no unique crossing.
    if (x < nx ? plane < x || plane > nx : plane > x || plane < nx)
        return {false, invalid, 0};
    if (plane == x) return {true, y, 0};
    if (plane == nx) return {true, ny, 1};
    // Strict endpoint test above; no absolute epsilon that would erase short segments.
    const double span = double(nx) - x;
    const double t = (double(plane) - x) / span;
    if (!(t >= 0 && t <= 1)) return {false, invalid, 0};
    if (y == ny && y != 0) return {true, y, t};
    // Compute both weights independently: 1 - t loses the small weight
    // when t rounds to 1. Clamp roundoff before narrowing to float.
    const double height = ((double(nx) - plane) * y + (double(plane) - x) * ny) / span;
    const float low = y < ny ? y : ny;
    const float high = y < ny ? ny : y;
    return {true, height < low ? low : height > high ? high : float(height), t};
}
constexpr float crossing(float x, float y, float nx, float ny, float plane) {
    return intersectVertical(x, y, nx, ny, plane).y;
}
}
