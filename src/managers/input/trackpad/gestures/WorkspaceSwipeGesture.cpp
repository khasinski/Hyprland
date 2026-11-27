#include "WorkspaceSwipeGesture.hpp"

#include "../../../../Compositor.hpp"
#include "../../../../state/WorkspaceState.hpp"
#include "../../../../desktop/state/FocusState.hpp"
#include "../../../../render/Renderer.hpp"

#include "../../UnifiedWorkspaceSwipeGesture.hpp"

CWorkspaceSwipeGesture::~CWorkspaceSwipeGesture() {
    cancel();
}

void CWorkspaceSwipeGesture::cancel() {
    const auto SESSION = m_sessionID;
    m_sessionID        = 0;
    if (SESSION && g_pUnifiedWorkspaceSwipe && SESSION == g_pUnifiedWorkspaceSwipe->sessionID())
        g_pUnifiedWorkspaceSwipe->cancel();
}

void CWorkspaceSwipeGesture::begin(const ITrackpadGesture::STrackpadGestureBegin& e) {
    cancel();
    if (e.swipe)
        m_velocity.reset(e.previousSwipeTimeMs);
    ITrackpadGesture::begin(e);

    static auto PSWIPENEW = CConfigValue<Config::BOOL>("gestures:workspace_swipe_create_new");

    if (g_pSessionLockManager->isSessionLocked() || g_pUnifiedWorkspaceSwipe->isGestureInProgress())
        return;

    const auto MONITOR = Desktop::focusState()->monitor();
    if (!MONITOR)
        return;

    int onMonitor = 0;
    for (auto const& w : State::Workspace::state()->workspaces()) {
        if (w->m_monitor == MONITOR && w->type() != Workspace::eWorkspaceType::SPECIAL)
            onMonitor++;
    }

    if (onMonitor < 2 && !*PSWIPENEW)
        return; // disallow swiping when there's 1 workspace on a monitor

    if (g_pUnifiedWorkspaceSwipe->begin(MONITOR))
        m_sessionID = g_pUnifiedWorkspaceSwipe->sessionID();
}

void CWorkspaceSwipeGesture::update(const ITrackpadGesture::STrackpadGestureUpdate& e) {
    if (!m_sessionID || m_sessionID != g_pUnifiedWorkspaceSwipe->sessionID())
        return;

    const float  DELTA = distance(e);

    static auto  PSWIPEINVR = CConfigValue<Config::BOOL>("gestures:workspace_swipe_invert");

    const double D = g_pUnifiedWorkspaceSwipe->m_delta + (*PSWIPEINVR ? -DELTA : DELTA);
    if (e.swipe)
        m_velocity.update(e.swipe->timeMs, D - g_pUnifiedWorkspaceSwipe->m_delta);
    g_pUnifiedWorkspaceSwipe->update(D);
}

void CWorkspaceSwipeGesture::end(const ITrackpadGesture::STrackpadGestureEnd& e) {
    const auto SESSION = m_sessionID;
    m_sessionID        = 0;
    if (!SESSION || SESSION != g_pUnifiedWorkspaceSwipe->sessionID())
        return;

    static auto SPEED = CConfigValue<Config::INTEGER>("gestures:workspace_swipe_release_speed");
    if (e.swipe && *SPEED > 0) {
        const double velocity = m_velocity.at(e.swipe->timeMs);
        g_pUnifiedWorkspaceSwipe->endSegment(!e.swipe->cancelled && velocity * g_pUnifiedWorkspaceSwipe->m_delta > 0 && std::abs(velocity) >= *SPEED);
    } else
        g_pUnifiedWorkspaceSwipe->end();
}

bool CWorkspaceSwipeGesture::isDirectionSensitive() {
    return true;
}
