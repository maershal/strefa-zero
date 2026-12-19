#pragma once
#include "game/input.hpp"

#include <algorithm>
#include <cmath>
namespace strefa::game {
namespace pose_shared {
using vec2 = Vec2;
inline float length(Vec2 v) {
    return std::hypot(v.x, v.y);
}
inline float clamp(float x, float lo, float hi) {
    return std::clamp(x, lo, hi);
}
inline float max(float a, float b) {
    return std::max(a, b);
}
inline float min(float a, float b) {
    return std::min(a, b);
}
inline float dot(Vec2 a, Vec2 b) {
    return a.x * b.x + a.y * b.y;
}
using std::abs;
using std::acos;
using std::atan2;
using std::cos;
using std::sin;
using std::sqrt;
#include "../../assets/shaders/soldier_pose.glsl"
// After the pose it depends on.
#include "../../assets/shaders/soldier_hit.glsl"
} // namespace pose_shared
using Limb = pose_shared::PoseLimb;
using SoldierPose = pose_shared::SoldierPose;
using BodyHit = pose_shared::BodyHit; // zone: pose_shared::BODY_*
inline Limb two_bone(Vec2 root, Vec2 target, float upper, float lower, float bend) {
    return pose_shared::poseLimb(root, target, upper, lower, bend);
}
inline SoldierPose pose(const PlayerState& p) {
    return pose_shared::soldierPose(p.feet, p.velocity, p.aim, p.stride, p.recoil, p.landing, p.stride_blend,
                                    p.grounded);
}
// First body contact of an attack segment; `pose` is the pose of the physics tick, not an interpolated one.
inline BodyHit body_hit(const SoldierPose& pose, Vec2 from, Vec2 to) {
    return pose_shared::soldierHit(pose, from, to);
}
} // namespace strefa::game
