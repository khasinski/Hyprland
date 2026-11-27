#include "WorkspaceSwipeVelocity.hpp"

#include <cmath>

// Time constant in milliseconds. Use the input timestamps so coalesced
// reports and a pause immediately before release get the same time scale.
static constexpr double FILTER_MS = 32;

void                    Input::CWorkspaceSwipeVelocity::reset(uint32_t time) {
    m_time     = time;
    m_velocity = 0;
    m_pending  = 0;
}

void Input::CWorkspaceSwipeVelocity::update(uint32_t time, double delta) {
    m_pending += delta;
    const auto elapsed = time - m_time;
    if (!elapsed)
        return;

    const double weight = -std::expm1(-static_cast<double>(elapsed) / FILTER_MS);
    m_velocity += weight * ((1000.0 * m_pending / elapsed) - m_velocity);
    m_pending = 0;
    m_time    = time;
}

double Input::CWorkspaceSwipeVelocity::at(uint32_t time) const {
    return m_velocity * std::exp(-static_cast<double>(time - m_time) / FILTER_MS);
}
