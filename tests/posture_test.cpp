#include "../firmware/PostureMonitor/posture.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace posture;
int main() {
    assert(dominantAxis({-1,0,0}) == 0);
    assert(dominantAxis({0,1,0}) == 1);
    assert(dominantAxis({0,0,-1}) == 2);
    for(auto v : {Vec3{1,0,0},Vec3{-1,0,0},Vec3{0,1,0},Vec3{0,-1,0},Vec3{0,0,1},Vec3{0,0,-1}}) {
        int axis=dominantAxis(v);
        Tilt t=tilt(v,axis,axisValue(v,axis)<0?-1:1);
        assert(std::fabs(t.pitch)<0.001f && std::fabs(t.roll)<0.001f);
    }
    assert(std::fabs(tilt({0.5f,0,0.8660254f},2,1).pitch-30)<0.01f);
    assert(std::fabs(angleDifference(-179,179)-2)<0.01f);
    Detector d;
    assert(d.update({0,0},false,100)==State::Upright);
    assert(d.update({10,0},false,200)==State::Deviation);
    assert(d.update({10,0},false,5199)==State::Deviation);
    assert(d.update({10,0},false,5200)==State::Slouch);
    assert(d.update({10,0},true,5300)==State::Moving);
    assert(d.update({10,0},false,5400)==State::Deviation);
    assert(d.update({0,0},false,5500)==State::Upright);
    assert(d.update({-10,0},false,5600)==State::Deviation);
    d.reset();
    assert(d.update({0,15},false,UINT32_MAX-2000)==State::Deviation);
    assert(d.update({0,15},false,2999)==State::Slouch);
    MotionWindow m;
    for(int i=0;i<49;++i) assert(m.update(1,0));
    assert(!m.update(1,0));
    assert(m.update(1,9));
    for(int i=0;i<49;++i) assert(m.update(1,0));
    assert(!m.update(1,0));
    std::cout << "Posture logic tests passed\n";
}
