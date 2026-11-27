#pragma once

#include <cstdint>

namespace Input {
    class CWorkspaceSwipeVelocity {
      public:
        void   reset(uint32_t time);
        void   update(uint32_t time, double delta);
        double at(uint32_t time) const;

      private:
        uint32_t m_time     = 0;
        double   m_velocity = 0;
        double   m_pending  = 0;
    };
}
