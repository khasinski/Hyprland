#pragma once
#include <algorithm>
#include <cmath>

// Normalized desktop widths, seconds, and widths per second.
struct SSpaceMotion {
    double position = 0, peak = 0, velocity = 0, elapsed = 0;
    void   sample(double dx, double dt) {
        if (dt <= 0)
            return;
        elapsed += dt;
        double speed = dx / dt;
        double n     = dt / 0.008;
        double alpha = std::pow(0.85, n);
        if (std::abs(speed) > std::abs(velocity))
            alpha = std::lerp(std::exp2(-2 * n), std::pow(0.8, n), std::clamp(elapsed / 0.4, 0., 1.));
        velocity    = std::lerp(speed, velocity, alpha);
        double next = std::clamp(position + dx, -1., 1.);
        if (next * position <= 0)
            peak = 0;
        position = next;
        peak     = std::max(peak, std::abs(next));
    }
    int destination(double inertia) const {
        double weight    = position * velocity < 0 ? 0.25 : 1.;
        double predicted = position + (velocity * inertia * weight);
        if (position * predicted <= 0 || std::abs(predicted) <= 0.5 || std::abs(predicted) < 0.60 * peak)
            return 0;
        return position > 0 ? 1 : -1;
    }
    bool settle(int target, double frame) {
        double before = target - position;
        velocity      = (0.695 * velocity) + (2 * before);
        position += frame * velocity;
        if (before * (target - position) <= 0 || (std::abs(velocity) < 0.01 && std::abs(target - position) < 0.002)) {
            position = target;
            return true;
        }
        return false;
    }
};
