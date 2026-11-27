#include "motion.hpp"
#include <gtest/gtest.h>
TEST(WorkspaceSwipePrototype, MotionAndRelease) {
    for (int hz : {60, 125, 240}) {
        SSpaceMotion m;
        for (int i = 0; i < hz / 10; i++)
            m.sample(2.8 / hz, 1. / hz);
        EXPECT_TRUE(m.destination(.5) == 1);
        for (int i = 0; i < hz / 3; i++)
            m.sample(0, 1. / hz);
        EXPECT_TRUE(m.destination(.5) == 0);
        SSpaceMotion reverse;
        for (int i = 0; i < hz / 3; i++)
            reverse.sample(2. / hz, 1. / hz);
        for (int i = 0; i < hz / 10; i++)
            reverse.sample(-2. / hz, 1. / hz);
        EXPECT_TRUE(reverse.destination(.5) == 0);
        for (int i = 0; i < hz / 2; i++)
            reverse.sample(-2. / hz, 1. / hz);
        EXPECT_TRUE(reverse.destination(.5) == -1);
        for (unsigned i = 0; i < 400 && !reverse.settle(-1, 1. / hz); i++) {}
        EXPECT_TRUE(reverse.position == -1);
    }
}
