#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/managers/input/trackpad/TrackpadGestures.hpp>
#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/managers/input/UnifiedWorkspaceSwipeGesture.hpp>
#include <hyprland/src/managers/SessionLockManager.hpp>
#include <hyprland/src/protocols/ShortcutsInhibit.hpp>
#include <lua.hpp>
#include <chrono>
#include "motion.hpp"
#include "contact_motion.hpp"
#include <hyprland/src/managers/input/trackpad/gestures/WorkspaceSwipeGesture.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/config/ConfigValue.hpp>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <string_view>

namespace {
    constexpr int              MAX_SLOTS = 32;
    constexpr std::string_view PAD_NAME  = "PIXA3854:00 093A:1343 Touchpad";
    int                        pad = -1, slots = 0, resolution = 0, yResolution = 0;
    using SlotValues = std::array<int, MAX_SLOTS + 1>;
    struct SFrame {
        SlotValues ids{}, x{};
    };
    SFrame           previous;
    wl_event_source* timer = nullptr;
    enum class ePhase : uint8_t {
        IDLE,
        TRACKING,
        SETTLING,
    };
    ePhase           phase = ePhase::IDLE;
    SSpaceMotion     motion;
    int              target = 0;
    double           last = 0, frameTime = 0, frameDebt = 0;
    bool             nativeEnded     = false;
    constexpr double FULL_TRAVEL_MM  = 65;
    constexpr double INERTIA_SECONDS = 0.5;
    double           clockSeconds() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    std::vector<CHyprSignalListener> listeners;

    bool                             snapshot(SFrame& frame) {
        frame.ids[0]     = ABS_MT_TRACKING_ID;
        frame.x[0]       = ABS_MT_POSITION_X;
        const auto bytes = (slots + 1) * sizeof(int);
        return pad >= 0 && ioctl(pad, EVIOCGMTSLOTS(bytes), frame.ids.data()) == 0 && ioctl(pad, EVIOCGMTSLOTS(bytes), frame.x.data()) == 0;
    }

    bool findPad() {
        SFrame probe;
        if (snapshot(probe))
            return true;
        if (pad >= 0)
            close(std::exchange(pad, -1));
        DIR* directory = opendir("/proc/self/fd");
        if (!directory)
            return false;
        while (auto* entry = readdir(directory)) {
            char* tail = nullptr;
            long  fd   = strtol(entry->d_name, &tail, 10);
            if (*tail || fd < 0)
                continue;
            char          name[256]{};
            input_absinfo count{}, x{}, y{};
            if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) < 0 || name != PAD_NAME || ioctl(fd, EVIOCGABS(ABS_MT_SLOT), &count) < 0 ||
                ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &x) < 0 || ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &y) < 0 || y.resolution <= 0 || count.minimum != 0 ||
                count.maximum >= MAX_SLOTS || x.resolution <= 0)
                continue;
            slots       = count.maximum + 1;
            resolution  = x.resolution;
            yResolution = y.resolution;
            pad         = fcntl(fd, F_DUPFD_CLOEXEC, 3);
            if (snapshot(probe))
                break;
            if (pad >= 0)
                close(std::exchange(pad, -1));
        }
        closedir(directory);
        return pad >= 0;
    }

    void render() {
        static auto distance = CConfigValue<Config::INTEGER>("gestures:workspace_swipe_distance");
        g_pUnifiedWorkspaceSwipe->update(motion.position * *distance);
    }

    void complete(int destination) {
        phase = ePhase::IDLE;
        wl_event_source_timer_update(timer, 0);
        if (g_pUnifiedWorkspaceSwipe->isGestureInProgress()) {
            motion.position = destination;
            render();
            g_pUnifiedWorkspaceSwipe->end();
        }
    }

    int tick(void*) {
        if (phase == ePhase::IDLE)
            return 0;
        if (g_pSessionLockManager->isSessionLocked() || !g_pUnifiedWorkspaceSwipe->isGestureInProgress()) {
            complete(0);
            return 0;
        }
        double now = clockSeconds(), dt = now - last;
        last = now;
        if (phase == ePhase::TRACKING) {
            SFrame current;
            if (!snapshot(current)) {
                complete(0);
                return 0;
            }
            int    count = 0;
            double dx    = 0;
            for (int i = 1; i <= slots; ++i) {
                if (current.ids[i] >= 0 && current.ids[i] == previous.ids[i]) {
                    dx += current.x[i] - previous.x[i];
                    ++count;
                }
            }
            previous = current;
            if (count) {
                static auto invert = CConfigValue<Config::INTEGER>("gestures:workspace_swipe_invert");
                motion.sample((*invert ? -dx : dx) / count / resolution / FULL_TRAVEL_MM, dt);
                if (dx != 0)
                    render();
            } else {
                motion.sample(0, dt);
                target    = motion.destination(INERTIA_SECONDS);
                phase     = ePhase::SETTLING;
                frameDebt = 0;
            }
        } else {
            frameDebt += dt;
            while (frameDebt >= frameTime) {
                frameDebt -= frameTime;
                if (motion.settle(target, frameTime)) {
                    complete(target);
                    return 0;
                }
            }
            render();
        }
        wl_event_source_timer_update(timer, 8);
        return 0;
    }

    class CSpaceGesture final : public CWorkspaceSwipeGesture {
        bool m_native = false;

      public:
        void begin(const STrackpadGestureBegin& e) override {
            if (phase == ePhase::SETTLING)
                complete(target);
            if (phase != ePhase::IDLE)
                return;
            CWorkspaceSwipeGesture::begin(e);
            if (!g_pUnifiedWorkspaceSwipe->isGestureInProgress())
                return;
            m_native = !findPad() || !snapshot(previous) || std::none_of(previous.ids.begin() + 1, previous.ids.begin() + 1 + slots, [](int id) { return id >= 0; });
            if (m_native)
                return;
            motion       = {};
            nativeEnded  = false;
            phase        = ePhase::TRACKING;
            last         = clockSeconds();
            auto monitor = Desktop::focusState()->monitor();
            frameTime    = 1. / (monitor && monitor->m_refreshRate > 1 ? monitor->m_refreshRate : 60.);
            wl_event_source_timer_update(timer, 8);
        }
        void update(const STrackpadGestureUpdate& e) override {
            if (m_native)
                CWorkspaceSwipeGesture::update(e);
        }
        void end(const STrackpadGestureEnd& e) override {
            if (m_native)
                CWorkspaceSwipeGesture::end(e);
            m_native    = false;
            nativeEnded = true;
        }
    };
    // Some libinput sequences keep producing pointer or scroll events after a
    // late third contact. Check the pad only while such events are arriving.
    bool recoverHorizontal() {
        static SFrame     origin;
        static SlotValues originY;
        static double     observed = 0;
        if (phase != ePhase::IDLE || pad < 0 || g_pSessionLockManager->isSessionLocked() || PROTO::shortcutsInhibit->isInhibited() || g_pInputManager->getModsFromAllKBs() ||
            g_pUnifiedWorkspaceSwipe->isGestureInProgress()) {
            observed = 0;
            return false;
        }
        SFrame current;
        if (!snapshot(current)) {
            observed = 0;
            return false;
        }
        int contacts = std::count_if(current.ids.begin() + 1, current.ids.begin() + 1 + slots, [](int id) { return id >= 0; });
        if (contacts != 3 && contacts != 4) {
            observed = 0;
            return false;
        }
        SlotValues y{};
        y[0] = ABS_MT_POSITION_Y;
        if (ioctl(pad, EVIOCGMTSLOTS((slots + 1) * sizeof(int)), y.data()) < 0) {
            observed = 0;
            return false;
        }
        double now = clockSeconds();
        if (now - observed > 0.12 || origin.ids != current.ids) {
            origin   = current;
            originY  = y;
            observed = now;
            return false;
        }
        observed = now;
        SHorizontalContacts movement;
        for (int i = 1; i <= slots; ++i) {
            if (current.ids[i] >= 0)
                movement.add(static_cast<double>(current.x[i] - origin.x[i]) / resolution, static_cast<double>(y[i] - originY[i]) / yResolution);
        }
        if (!movement.matches())
            return false;
        observed = 0;
        CSpaceGesture recovered;
        recovered.begin({});
        if (phase != ePhase::TRACKING)
            return false;
        nativeEnded = true;
        return true;
    }

}

// Hyprland requires an owning std::string at this ABI boundary.
// NOLINTNEXTLINE(modernize-use-string-view)
APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}
APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    if (std::string(__hyprland_api_get_hash()) != __hyprland_api_get_client_hash())
        throw std::runtime_error("workspace swipe: incompatible Hyprland version");
    timer = wl_event_loop_add_timer(g_pCompositor->m_wlEventLoop, tick, nullptr);
    if (!timer)
        throw std::runtime_error("workspace swipe: cannot allocate timer");
    auto& events   = Event::bus()->m_events;
    auto  suppress = [](const auto&, Event::SCallbackInfo& info) {
        if (phase == ePhase::TRACKING && nativeEnded)
            info.cancelled = true;
    };
    listeners.push_back(events.gesture.swipe.begin.listen(suppress));
    listeners.push_back(events.gesture.swipe.update.listen(suppress));
    listeners.push_back(events.gesture.swipe.end.listen(suppress));
    listeners.push_back(events.gesture.pinch.begin.listen(suppress));
    listeners.push_back(events.gesture.pinch.update.listen(suppress));
    listeners.push_back(events.gesture.pinch.end.listen(suppress));
    findPad();
    listeners.push_back(events.input.mouse.move.listen([](const auto&, Event::SCallbackInfo& info) {
        if ((phase == ePhase::TRACKING && nativeEnded) || recoverHorizontal())
            info.cancelled = true;
    }));
    listeners.push_back(events.input.mouse.axis.listen([](const auto& e, Event::SCallbackInfo& info) {
        if (e.source == WL_POINTER_AXIS_SOURCE_FINGER && (phase == ePhase::TRACKING || recoverHorizontal()))
            info.cancelled = true;
    }));
    listeners.push_back(events.config.reloaded.listen([] {
        if (phase != ePhase::IDLE)
            complete(0);
    }));
    HyprlandAPI::addLuaFunction(handle, "workspace_swipe", "available", [](lua_State* L) {
        lua_pushboolean(L, findPad());
        return 1;
    });
    HyprlandAPI::addLuaFunction(handle, "workspace_swipe", "bind", [](lua_State* L) {
        auto fingers = luaL_checkinteger(L, 1);
        auto result  = g_pTrackpadGestures->addGesture(makeUnique<CSpaceGesture>(), fingers, TRACKPAD_GESTURE_DIR_HORIZONTAL, 0, 1, false);
        if (!result)
            return luaL_error(L, "%s", result.error().c_str());
        return 0;
    });
    return {.name = "workspace-swipe", .description = "Physical-distance workspace swipe with signed release velocity", .author = "local", .version = "4"};
}
APICALL EXPORT void PLUGIN_EXIT() {
    if (phase != ePhase::IDLE)
        complete(0);
    for (int n : {3, 4}) {
        if (const auto result = g_pTrackpadGestures->removeGesture(n, TRACKPAD_GESTURE_DIR_HORIZONTAL, 0, 1, false); !result)
            Log::logger->log(Log::DEBUG, "workspace-swipe: {}", result.error());
    }
    listeners.clear();
    if (timer)
        wl_event_source_remove(std::exchange(timer, nullptr));
    if (pad >= 0)
        close(std::exchange(pad, -1));
}
