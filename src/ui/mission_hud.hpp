#pragma once
#include "game/hit_confirmation.hpp"
#include "game/input.hpp"
#include "gpu/mission.hpp"
#include "ui/view.hpp"

#include <cstdint>
#include <optional>

namespace strefa::ui {

struct MissionHudInput {
    game::TickInput controls;
    bool reset{}, toggle_pause{};
    std::optional<game::MissionVariant> select; // start this variant; reset repeats the current one
};
// Read-only presentation DTO of the GPU mission. No UI dependency on the simulation owner.
struct MissionHudView {
    game::PlayerState actor;
    int ammo{}, destroyed{};
    game::Stock stock;
    float reloading{}, fuel_limit{1.5F};
    std::uint64_t tick{};
    bool finished{};
    game::HitSignal signal; // from the confirmed events, not from the asynchronous snapshot
    MissionHudView(const gpu::MissionSnapshot& state, const game::HitSignal& hit_signal)
        : ammo(static_cast<int>(state.inventory[0])),
          destroyed(static_cast<int>(state.inventory[2])),
          stock(game::Stock::unpack(state.inventory[1])),
          reloading(state.timers[1]),
          tick(state.status[2]),
          finished(state.status[3] != 0),
          signal(hit_signal) {
        actor.feet = {state.actor[0], state.actor[1]};
        actor.aim = {state.aim[0], state.aim[1]};
        actor.fuel = state.aim[2];
    }
    const game::PlayerState& player() const { return actor; }
    int score() const { return destroyed; }
    int ammunition() const { return ammo; }
    int grenade_stock() const { return static_cast<int>(stock.grenades); }
    const game::Stock& weapons() const { return stock; }
    float reload_remaining() const { return reloading; }
    float fuel_capacity() const { return fuel_limit; }
    std::uint64_t ticks() const { return tick; }
};
struct MissionHudFrame {
    Image world;
    MissionHudView game;
    MissionHudInput& input;
    bool focused{}, scene_mission{true}, paused{};
    int* vfx_quality{};
    int* lighting_quality{};
    std::array<float, 2> camera{};
    const ClockStats* clock{};
    bool arena{};
};
[[nodiscard]] Action draw_mission_hud(MissionHudFrame& hud, const FrameInfo& frame, const Fonts& fonts);

} // namespace strefa::ui
