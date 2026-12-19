#pragma once
#include "game/world_protocol.hpp"
#include "gpu/dimensions.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace strefa::gpu {
// One-shot weapon selection and detonation sit above the five original bits (recordings v1-v3 use only those).
enum MissionButton : unsigned {
    jump = 1,
    jet = 2,
    fire = 4,
    reload = 8,
    grenade = 16,
    select_rifle = 32,
    select_shotgun = 64,
    select_c4 = 128,
    detonate = 256
};
inline constexpr unsigned mission_buttons_mask = 511;
struct MissionInput {
    float move{}, aim_x{100}, aim_y{170};
    unsigned buttons{};
};
// Mirrors mission_state.glsl, std430. Snapshot is diagnostic/presentation only;
// Physical fields are never consumed for authoritative CPU collision. Rules
// below are overlaid from GameplaySession; reliable events use a separate ring.
struct MissionSnapshot {
    std::array<float, 4> actor{}, previous{}, aim{}, locomotion{}, timers{};
    std::array<std::uint32_t, 4> status{}, inventory{}, counts{}, events{};
    std::array<float, 4> control{}, exit{}, body{}, blast{}, flash{};
    std::array<std::array<float, 4>, 3> targets{};
};
static_assert(sizeof(MissionSnapshot) == 272);
static_assert(offsetof(MissionSnapshot, status) == 80);
struct MissionConfig {
    float spawn_x{24}, spawn_y{187}, relative_density{.9F};
    std::array<float, 4> exit{300, 164, 316, 187};
    std::array<std::array<float, 4>, 3> targets{{{54, 177, 3, 0}, {164, 177, 3, 0}, {276, 177, 3, 0}}};
    game::MissionVariant variant{game::MissionVariant::classic};
};
struct Explosion {
    std::uint32_t id{};
    float x{}, y{}, radius{20}, impulse{70};
};
inline constexpr unsigned bullet_capacity = 128, grenade_capacity = 8;
inline constexpr std::size_t explosion_offset =
        32 + sizeof(MissionSnapshot) + (bullet_capacity + grenade_capacity) * 32;
inline constexpr std::size_t transport_offset = explosion_offset + 32;
inline constexpr std::size_t command_offset = transport_offset + 16;
inline constexpr std::size_t event_offset = command_offset + sizeof(game::CommandBatch);
// Batched explosions (mission_state.glsl): shapes, IDs, then the header {count, tick, written, 0}.
inline constexpr unsigned blasts_per_tick = 8;
inline constexpr std::size_t blast_offset = event_offset + sizeof(game::EventBatch);
inline constexpr std::size_t blast_header_offset = blast_offset + blasts_per_tick * 32;
inline constexpr std::size_t blast_end_offset = blast_header_offset + 16; // end of the ExplosionSystem::upload range
// Arena section, private to the arena variant and all zero in every other scene. ID 0 is the player in
// MissionSnapshot; rivals[i] holds ID i + 1, and only ID 1 is active for now.
struct alignas(16) ArenaActor {
    std::array<float, 4> actor{}, previous{}, aim{}, locomotion{}; // as in MissionSnapshot
    std::array<std::uint32_t, 4> identity{};                       // ID, life, active, outfit
};
inline constexpr unsigned arena_rivals = 16;
struct alignas(16) ArenaState {
    std::array<std::uint32_t, 4> header{}; // active, generation, rival count, 0
    std::array<ArenaActor, arena_rivals> rivals{};
};
inline constexpr std::size_t arena_offset = blast_end_offset;
inline constexpr std::size_t mission_buffer_size = arena_offset + sizeof(ArenaState);
static_assert(sizeof(ArenaActor) == 80 && offsetof(ArenaActor, identity) == 64);
static_assert(sizeof(ArenaState) == 1296 && offsetof(ArenaState, rivals) == 16);
static_assert(blast_end_offset == 14464 && arena_offset % 16 == 0 && mission_buffer_size == 15760);
} // namespace strefa::gpu
