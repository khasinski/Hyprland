#include "motion.hpp"
#include <cassert>
int main() {
    for (int hz : {60,125,240}) {
        SpaceMotion m;
        for (int i=0;i<hz/10;i++) m.sample(2.8/hz,1./hz);
        assert(m.destination(.5)==1);
        for (int i=0;i<hz/3;i++) m.sample(0,1./hz);
        assert(m.destination(.5)==0);
        SpaceMotion reverse;
        for (int i=0;i<hz/3;i++) reverse.sample(2./hz,1./hz);
        for (int i=0;i<hz/10;i++) reverse.sample(-2./hz,1./hz);
        assert(reverse.destination(.5)==0);
        for (int i=0;i<hz/2;i++) reverse.sample(-2./hz,1./hz);
        assert(reverse.destination(.5)==-1);
        for (unsigned i=0;i<400&&!reverse.settle(-1,1./hz);i++) {}
        assert(reverse.position==-1);
    }
}
