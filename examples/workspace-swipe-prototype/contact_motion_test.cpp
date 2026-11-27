#include "contact_motion.hpp"
#include <cassert>

int main() {
    for (int sign : {-1, 1}) {
        HorizontalContacts movement;
        movement.add(sign * 2, 0);
        movement.add(sign * 2, 0);
        assert(!movement.matches());
        movement.add(0, 0);
        assert(movement.matches());
        movement.add(sign * 2, 0);
        assert(movement.matches());
        movement.add(sign * 2, 0);
        assert(!movement.matches());
    }
    for (const auto extra : {0., -3.}) {
        HorizontalContacts movement;
        movement.add(3, 0);
        movement.add(extra == 0 ? 1 : 3, 0);
        movement.add(extra, 0);
        assert(!movement.matches());
    }
    HorizontalContacts vertical;
    for (int i = 0; i < 3; ++i)
        vertical.add(2, 3);
    assert(!vertical.matches());
}
