#include "game/animation.hpp"
#include "game/input.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace strefa;
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error{message};
}
void input_edges() {
    game::InputBuffer buffer;
    game::TickInput press;
    press.jump = press.grenade = press.reload = press.fire = true;
    buffer.submit(press);
    press.jump = press.grenade = press.reload = false;
    buffer.submit(press);
    const auto first = buffer.consume(), second = buffer.consume();
    check(first.jump && first.grenade && first.reload && !second.jump && !second.grenade && !second.reload,
          "Action edges must survive zero-tick frames and be consumed exactly once");
    check(first.fire && second.fire, "Held fire must survive catch-up ticks");
    buffer.clear();
    check(!buffer.consume().fire, "Focus loss must clear held controls");
}
// soldier_pose.glsl compiled as C++: bone lengths hold and the rig stays finite in motion.
void animation_constraints() {
    const auto arm = game::two_bone({0, 0}, {100, 0}, 4, 3, 1);
    check(std::abs(std::hypot(arm.joint.x, arm.joint.y) - 4) < 1e-4F, "IK upper bone length");
    check(std::abs(std::hypot(arm.end.x - arm.joint.x, arm.end.y - arm.joint.y) - 3) < 1e-4F, "IK lower bone length");
    game::PlayerState player;
    player.velocity = {40, 0};
    player.aim = {.8F, -.6F};
    player.stride = 2.5F;
    player.recoil = 1;
    player.stride_blend = 1;
    const auto pose = game::pose(player);
    check(std::isfinite(pose.near_arm.joint.x) && std::isfinite(pose.near_leg.joint.y), "Rig remains finite");
}
using game::Vec2;
using namespace game::pose_shared; // BODY_* zones and shapes
game::PlayerState soldier() {
    game::PlayerState p;
    p.feet = {100, 150};
    return p;
}
game::PlayerState mirrored(game::PlayerState p) {
    p.aim.x = -p.aim.x;
    p.velocity.x = -p.velocity.x;
    p.stride = -p.stride; // swaps the foot offsets, keeps the lift
    return p;
}
Vec2 mirrored(Vec2 v, Vec2 feet) {
    return {2 * feet.x - v.x, v.y};
}
bool near(float a, float b, float tolerance = 2e-3F) {
    return std::abs(a - b) <= tolerance;
}
// Checks the zone and entry of one segment, then the same segment against the mirrored soldier.
game::BodyHit expect(const game::PlayerState& p, Vec2 from, Vec2 to, int zone, const char* message) {
    const auto hit = game::body_hit(game::pose(p), from, to);
    const auto other = game::body_hit(game::pose(mirrored(p)), mirrored(from, p.feet), mirrored(to, p.feet));
    check(hit.zone == zone && other.zone == zone, message);
    check(std::isfinite(hit.u) && hit.u >= 0 && hit.u <= 1 && near(hit.u, other.u), message);
    check(near(hit.point.x, from.x + (to.x - from.x) * hit.u) && near(hit.point.y, from.y + (to.y - from.y) * hit.u),
          message);
    return hit;
}
bool in_movement_capsule(Vec2 p, Vec2 feet) {
    const Vec2 q = p - feet;
    return std::hypot(q.x, q.y - std::clamp(q.y, -14.0F, -4.0F)) < 4;
}
void hit_zones() {
    const auto player = soldier();
    const auto pose = game::pose(player);
    // Helmet only: above the face quad (top at head - 2), horizontally and from above.
    auto hit = expect(player, pose.head + Vec2{20, -2.3F}, pose.head + Vec2{-20, -2.3F}, BODY_HEAD, "Helmet only");
    check(hit.point.x > pose.head.x && hit.point.x < pose.head.x + 2.25F, "Helmet entry lies on its near side");
    hit = expect(player, pose.head + Vec2{0, -12.7F}, pose.head, BODY_HEAD, "Helmet from above");
    check(near(hit.u, 10 / 12.7F), "Helmet top is at head - 2.7");
    expect(player, pose.head + Vec2{20, -2.8F}, pose.head + Vec2{-20, -2.8F}, BODY_NONE, "Air above the helmet");
    // The hand under the barrel reaches past the movement capsule and is still hit.
    const Vec2 support = pose.far_arm.end;
    check(!in_movement_capsule(support, player.feet), "The far hand sticks out of the movement capsule");
    expect(player, support + Vec2{0, 5}, support, BODY_FAR_ARM, "Sticking-out far hand");
    expect(player, pose.near_arm.end, pose.near_arm.end, BODY_NEAR_ARM, "Trigger hand in front of the vest");
    // Pack only, behind the movement capsule and the vest.
    const Vec2 pack = pose.shoulder + Vec2{-2.5F, 1.5F};
    check(!in_movement_capsule(pack + Vec2{-1.6F, 0}, player.feet), "The pack sticks out of the movement capsule");
    hit = expect(player, pack + Vec2{-1.6F, -10}, pack + Vec2{-1.6F, 10}, BODY_PACK, "Pack only");
    hit = expect(player, pack + Vec2{-11.85F, 0}, pack, BODY_PACK, "Pack from behind");
    check(near(hit.u, 10 / 11.85F), "Pack back is at its drawn edge");
    // The weapon is not body: only the far hand and arm may be hit in front of the trigger hand.
    const Vec2 barrel = pose.gun + player.aim * 5;
    expect(player, barrel + Vec2{0, -5}, barrel + Vec2{0, 5}, BODY_NONE, "The weapon is not body");
    // Nor are the flame behind the soldier and the shadow under the feet.
    expect(player, player.feet + Vec2{-20, 2}, player.feet + Vec2{20, 2}, BODY_NONE, "The shadow is not body");
    expect(player, player.feet + Vec2{-3.8F, -4}, player.feet + Vec2{-3.8F, -2}, BODY_NONE, "The flame is not body");
}
void hit_motion() {
    auto running = soldier();
    running.velocity = {45, 0};
    running.stride = 1.5707963F; // feet 3 px in front of and behind the hip
    running.stride_blend = 1;
    const Vec2 feet = running.feet;
    expect(running, feet + Vec2{0, -1}, feet + Vec2{1, -1}, BODY_NONE, "Gap between the legs");
    expect(running, feet + Vec2{.3F, 5}, feet + Vec2{.3F, -1}, BODY_NONE, "Gap between the legs from below");
    check(in_movement_capsule(feet + Vec2{0, -1}, feet), "The gap is inside the movement capsule");
    expect(running, feet + Vec2{20, -1}, feet + Vec2{-20, -1}, BODY_NEAR_LEG, "Front leg of a runner");
    expect(running, feet + Vec2{-20, -1}, feet + Vec2{20, -1}, BODY_FAR_LEG, "Rear leg of a runner");

    auto jumping = soldier();
    jumping.grounded = false;
    jumping.velocity = {0, -85};
    const auto air = game::pose(jumping);
    expect(jumping, jumping.feet + Vec2{20, 0}, jumping.feet + Vec2{-20, 0}, BODY_FAR_LEG,
           "Only the far leg hangs low");
    expect(jumping, air.near_leg.end + Vec2{20, 0}, air.near_leg.end, BODY_NEAR_LEG, "Raised leg of a jump");

    // Recoil moves the shoulder .6 px back and the hand with the gun by up to 1.3 px.
    auto recoiling = soldier();
    const Vec2 tip = game::pose(recoiling).near_arm.end + Vec2{.35F, 0};
    expect(recoiling, tip, tip, BODY_NEAR_ARM, "Hand before recoil");
    recoiling.recoil = 1;
    check(game::body_hit(game::pose(recoiling), tip, tip).zone != BODY_NEAR_ARM, "Recoil pulls the hand back");
    const auto kicked = game::pose(recoiling);
    expect(recoiling, kicked.near_arm.end, kicked.near_arm.end, BODY_NEAR_ARM, "Hand under recoil");
}
void hit_order() {
    const auto player = soldier();
    const auto pose = game::pose(player);
    // The whole body at chest height: an arm from the front, the pack from behind.
    const Vec2 front = pose.shoulder + Vec2{20, 2}, back = pose.shoulder + Vec2{-20, 2};
    const auto forward = game::body_hit(pose, front, back), reverse = game::body_hit(pose, back, front);
    // The line meets the straight lower side of the far forearm 5.31 px in front of the shoulder.
    check(forward.zone == BODY_FAR_ARM && near(forward.u, (20 - 5.31F) / 40),
          "The far forearm is first from the front");
    check(reverse.zone == BODY_PACK, "The pack is first from behind");
    check(near(reverse.u, (20 - 2.5F - 1.85F) / 40), "Entry into the pack from behind");
    check(forward.point.x > pose.shoulder.x + 3 && forward.u < 1 - reverse.u, "Entries lie on opposite sides");
    // Starting inside several shapes: u is 0 and the zone drawn in front wins in both directions.
    const Vec2 chest = (pose.hip + pose.shoulder) * .5F + Vec2{-1.5F, 1};
    for (const Vec2 to : {front, back, chest})
        check(expect(player, chest, to, BODY_TORSO, "Start inside the vest").u == 0, "Start inside gives u = 0");
    const Vec2 hidden = pose.far_arm.root + Vec2{-.25F, .4F};
    expect(player, hidden, hidden, BODY_TORSO, "The vest hides the far arm root and the pack edge");
    const Vec2 thigh = pose.hip + Vec2{.2F, .9F}, belt = pose.hip + Vec2{-1.5F, .8F};
    expect(player, thigh, thigh, BODY_NEAR_LEG, "The near leg is drawn over the hip and the far leg");
    expect(player, belt, belt, BODY_TORSO, "The hip beside the legs belongs to the torso");
}
void hit_degenerate() {
    const auto pose = game::pose(soldier());
    // Tangent to the pack: inside the touching slack it counts, farther out it does not.
    const Vec2 pack = pose.shoulder + Vec2{-2.5F, 1.5F};
    const float edge = pack.x - 1.85F;
    const auto touch = game::body_hit(pose, {edge, pack.y - 10}, {edge, pack.y + 10});
    check(touch.zone == BODY_PACK && std::isfinite(touch.u) && near(touch.point.y, pack.y - 1.15F, .1F),
          "Side tangent");
    check(game::body_hit(pose, {edge - .01F, pack.y - 10}, {edge - .01F, pack.y + 10}).zone == BODY_NONE, "Near miss");
    const float top = pose.head.y - 2.7F;
    const auto graze = game::body_hit(pose, {pose.head.x - 10, top}, {pose.head.x + 10, top});
    check(graze.zone == BODY_HEAD && near(graze.u, .5F, .01F), "Tangent to the helmet top");
    // A segment that ends exactly on the helmet, and points on, inside and outside the body.
    const auto end = game::body_hit(pose, {pose.head.x, top - 10}, {pose.head.x, top});
    check(end.zone == BODY_HEAD && near(end.u, 1), "Contact at the end of the segment");
    const auto inside = game::body_hit(pose, pose.head, pose.head);
    check(inside.zone == BODY_HEAD && inside.u == 0 && inside.point.x == pose.head.x, "Point inside the head");
    check(game::body_hit(pose, {pose.head.x, top}, {pose.head.x, top}).zone == BODY_HEAD, "Point on the helmet");
    const Vec2 away{pose.head.x, top - 1};
    const auto outside = game::body_hit(pose, away, away);
    check(outside.zone == BODY_NONE && outside.u == 1 && outside.point.y == away.y, "Point outside the body");
    check(game::body_hit(pose, away, away + Vec2{1e-20F, 1e-20F}).zone == BODY_NONE, "Denormal segment");
    BodyShape point; // a fully degenerate shape still gives a finite entry
    point.a = point.b = {5, 0};
    point.radius = 0;
    point.zone = BODY_HEAD;
    check(near(shapeEntry({0, 0}, {10, 0}, point), .5F), "Zero-size shape");
}
// Independent reference: distance from the point to the axis of a shape.
bool holds(const BodyShape& s, Vec2 p, float margin) {
    const Vec2 axis = s.b - s.a, m = p - s.a;
    const float square = axis.x * axis.x + axis.y * axis.y;
    const float t = square > 0 ? std::clamp((m.x * axis.x + m.y * axis.y) / square, 0.0F, 1.0F) : 0;
    return std::hypot(m.x - axis.x * t, m.y - axis.y * t) <= s.radius + margin;
}
// Index of the first shape, front to back, that holds the point, or -1.
int shape_at(const game::SoldierPose& pose, Vec2 p, float margin) {
    for (int i = 0; i < BODY_SHAPES; ++i)
        if (holds(bodyShape(pose, i), p, margin)) return i;
    return -1;
}
void hit_sweep() {
    int hits = 0, misses = 0, inside = 0;
    for (int pose_index = 0; pose_index < 48; ++pose_index) {
        const auto k = static_cast<float>(pose_index);
        auto player = soldier();
        const float aim = k * .37F + .05F;
        player.aim = {std::cos(aim), std::sin(aim)};
        player.velocity = {45 * std::sin(k), 80 * std::cos(k * 1.7F)};
        player.stride = k * .9F;
        player.stride_blend = std::abs(std::sin(k * .6F));
        player.recoil = pose_index % 3 == 0 ? 1.0F : 0.0F;
        player.landing = pose_index % 5 == 0 ? 1.0F : 0.0F;
        player.grounded = pose_index % 4 != 0;
        const auto pose = game::pose(player);
        const Vec2 center = player.feet + Vec2{0, -9};
        for (int ray = 0; ray < 64; ++ray) {
            const float angle = static_cast<float>(ray) * .0981748F, offset = static_cast<float>(ray * 7 % 25) - 12;
            const Vec2 dir{std::cos(angle), std::sin(angle)}, side{-dir.y, dir.x};
            const Vec2 from = center + side * offset - dir * 20, to = center + side * offset + dir * 20;
            const auto hit = game::body_hit(pose, from, to);
            check(std::isfinite(hit.u) && hit.u >= 0 && hit.u <= 1, "Sweep: u is finite and in range");
            check((hit.zone == BODY_NONE) == (game::body_hit(pose, to, from).zone == BODY_NONE),
                  "Sweep: reversal keeps hit or miss");
            const auto flipped = game::body_hit(game::pose(mirrored(player)), mirrored(from, player.feet),
                                                mirrored(to, player.feet));
            check(near(hit.u, flipped.u, .01F) && hit.zone == flipped.zone,
                  "Sweep: the mirrored soldier gives the same entry and zone");
            // 400 steps of .1 px: nothing is touched before the entry, something is touched at it.
            for (int step = 0; step <= 400; ++step) {
                const float u = static_cast<float>(step) / 400;
                if (hit.zone != BODY_NONE && u >= hit.u) break;
                check(shape_at(pose, from + (to - from) * u, -2e-3F) < 0, "Sweep: no shape before the entry");
            }
            if (hit.zone != BODY_NONE) {
                bool on_zone = false;
                for (int i = 0; i < BODY_SHAPES; ++i)
                    on_zone = on_zone
                           || (bodyShape(pose, i).zone == hit.zone && holds(bodyShape(pose, i), hit.point, 3e-3F));
                check(on_zone, "Sweep: the entry lies on a shape of the returned zone");
            }
            // Points all over the body: the zone is that of the front shape (edges within .002 px are skipped).
            const Vec2 point = player.feet + Vec2{offset * .5F, -20.0F * static_cast<float>(ray) / 63};
            const int loose = shape_at(pose, point, 2e-3F), tight = shape_at(pose, point, -2e-3F);
            if (loose >= 0 && loose == tight) {
                const auto at = game::body_hit(pose, point, to);
                check(at.u == 0 && at.zone == bodyShape(pose, tight).zone,
                      "Sweep: a start inside takes the front zone");
                ++inside;
            }
            ++(hit.zone == BODY_NONE ? misses : hits);
        }
    }
    check(hits > 500 && misses > 500 && inside > 500, "Sweep covers hits, misses and starts inside");
}
} // namespace
int main() {
    try {
        input_edges();
        animation_constraints();
        hit_zones();
        hit_motion();
        hit_order();
        hit_degenerate();
        hit_sweep();
        std::cout << "PASS: input edges, pose/IK constraints, body hit zones\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
