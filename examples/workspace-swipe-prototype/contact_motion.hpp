#pragma once
#include <algorithm>
#include <cmath>

struct SHorizontalContacts {
    int  count = 0, left = 0, right = 0;

    void add(double dxMM, double dyMM) {
        ++count;
        if (std::abs(dxMM) < 2 || std::abs(dxMM) <= std::abs(dyMM))
            return;
        if (dxMM > 0)
            ++right;
        else
            ++left;
    }

    bool matches() const {
        return (count == 3 || count == 4) && !(left && right) && std::max(left, right) >= count - 1;
    }
};
