#pragma once
#include <cmath>
#include <cstdint>

namespace posture {
constexpr float kThresholdDeg = 10.0f;
constexpr uint32_t kSlouchMs = 5000;
constexpr float kPi = 3.14159265358979323846f;

struct Vec3 { float x, y, z; };
struct Tilt { float pitch, roll; };
enum class State { Calibrating, Moving, Upright, Deviation, Slouch };

inline float norm(Vec3 v) { return std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z); }
inline int dominantAxis(Vec3 v) {
    const float x = std::fabs(v.x), y = std::fabs(v.y), z = std::fabs(v.z);
    return x > y && x > z ? 0 : (y > z ? 1 : 2);
}
inline float axisValue(Vec3 v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

// Fix the mounting axis and its sign once at calibration. The angles describe
// relative tilt in device axes, not anatomical / world-coordinate orientation.
inline Tilt tilt(Vec3 v, int axis, float sign) {
    float vertical = axisValue(v, axis) * sign;
    float a = axis == 0 ? v.y : v.x;
    float b = axis == 2 ? v.y : v.z;
    const float deg = 180.0f / kPi;
    return {std::atan2(a, std::sqrt(vertical*vertical + b*b))*deg,
            std::atan2(b, vertical)*deg};
}
inline float angleDifference(float current, float reference) {
    float d = std::fmod(current-reference+180.0f, 360.0f);
    if (d < 0) d += 360.0f;
    return d - 180.0f;
}

class Detector {
    bool pending_ = false;
    uint32_t since_ = 0;
public:
    void reset() { pending_ = false; }
    State update(Tilt delta, bool moving, uint32_t now) {
        if (moving) { reset(); return State::Moving; }
        if (std::fabs(delta.pitch) < kThresholdDeg && std::fabs(delta.roll) < kThresholdDeg) {
            reset(); return State::Upright;
        }
        if (!pending_) { pending_ = true; since_ = now; }
        return uint32_t(now - since_) >= kSlouchMs ? State::Slouch : State::Deviation;
    }
};

inline const char* stateName(State s) {
    switch (s) {
        case State::Calibrating: return "calibrating";
        case State::Moving: return "moving";
        case State::Upright: return "upright";
        case State::Deviation: return "deviation";
        case State::Slouch: return "slouch";
    }
    return "calibrating";
}

class MotionWindow {
    static constexpr int N = 50;
    float accel_[N] = {}, gyro_[N] = {};
    int next_ = 0, count_ = 0;
public:
    void reset() { next_ = count_ = 0; }
    bool update(float acceleration, float gyro) {
        accel_[next_] = acceleration; gyro_[next_] = gyro;
        next_ = (next_ + 1) % N;
        if (count_ < N) ++count_;
        if (count_ < N) return true;
        float sum = 0, squares = 0, maxGyro = 0;
        for (int i=0; i<N; ++i) {
            sum += accel_[i]; squares += accel_[i]*accel_[i];
            if (gyro_[i] > maxGyro) maxGyro = gyro_[i];
        }
        const float mean = sum/N;
        return std::fabs(mean-1.0f) > 0.15f ||
               squares/N - mean*mean > 0.05f || maxGyro > 5.0f;
    }
};
}
