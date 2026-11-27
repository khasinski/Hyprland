#include <managers/input/WorkspaceSwipeVelocity.hpp>
#include <gtest/gtest.h>
#include <cmath>

TEST(WorkspaceSwipeVelocity, RatePauseAndReversal) {
    for (int rate : {60, 125, 240}) {
        Input::CWorkspaceSwipeVelocity velocity;
        velocity.reset(0);
        uint32_t last = 0;
        for (int i = 1; i <= rate; ++i) {
            const auto now = static_cast<uint32_t>(std::round(1000.0 * i / rate));
            velocity.update(now, 2.0 * (now - last));
            last = now;
        }
        EXPECT_NEAR(velocity.at(last), 2000, 1);
        EXPECT_LT(velocity.at(last + 160), 15);
        velocity.update(last + 60, -120);
        EXPECT_LT(velocity.at(last + 60), -1000);
    }
}

TEST(WorkspaceSwipeVelocity, DuplicateAndWrappedTimestamps) {
    Input::CWorkspaceSwipeVelocity velocity, reference;
    velocity.reset(UINT32_MAX - 4);
    velocity.update(UINT32_MAX - 4, 3);
    velocity.update(5, 7);
    reference.reset(0);
    reference.update(10, 10);
    EXPECT_DOUBLE_EQ(velocity.at(6), reference.at(11));
}
