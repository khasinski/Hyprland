#include "contact_motion.hpp"
#include <gtest/gtest.h>

TEST(WorkspaceSwipePrototype, ContactRecognition) {
    for (int sign : {-1, 1}) {
        SHorizontalContacts movement;
        movement.add(sign * 2, 0);
        movement.add(sign * 2, 0);
        EXPECT_TRUE(!movement.matches());
        movement.add(0, 0);
        EXPECT_TRUE(movement.matches());
        movement.add(sign * 2, 0);
        EXPECT_TRUE(movement.matches());
        movement.add(sign * 2, 0);
        EXPECT_TRUE(!movement.matches());
    }
    for (const auto extra : {0., -3.}) {
        SHorizontalContacts movement;
        movement.add(3, 0);
        movement.add(extra == 0 ? 1 : 3, 0);
        movement.add(extra, 0);
        EXPECT_TRUE(!movement.matches());
    }
    SHorizontalContacts vertical;
    for (int i = 0; i < 3; ++i)
        vertical.add(2, 3);
    EXPECT_TRUE(!vertical.matches());
}
