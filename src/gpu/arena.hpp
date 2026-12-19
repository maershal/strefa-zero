#pragma once
#include "gpu/mission.hpp"

#include <cstdint>
#include <vector>

// Arena variant of the mission scene: an empty ring, the player and one standing sparring partner.
namespace strefa::gpu {
class ParticleWorld;
// State of a mission generation before its first tick.
MissionSnapshot initial_mission(const MissionConfig& config, unsigned generation);
ArenaState initial_arena(unsigned generation);
MissionConfig arena_config();
std::vector<std::uint32_t> arena_walls();
// load() + configure_mission() on the same world, like ParticleWorld::reset_mission() for the classic mission.
void reset_arena(ParticleWorld& world);
} // namespace strefa::gpu
