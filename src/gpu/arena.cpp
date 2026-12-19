#include "gpu/arena.hpp"

#include "gpu/world.hpp"

#include <numbers>

namespace strefa::gpu {
namespace {
constexpr int floor_y = height - 5;
constexpr float fighter_distance = 14; // from the centre of the ring
} // namespace
MissionSnapshot initial_mission(const MissionConfig& config, unsigned generation) {
    MissionSnapshot g;
    g.actor = {config.spawn_x, config.spawn_y, 0, 0};
    g.previous = {config.spawn_x, config.spawn_y, config.spawn_x, config.spawn_y};
    g.aim = {1, 0, 1.5F, 0};
    g.status = {1, generation, 0, 0};
    g.inventory = {game::rifle_magazine, game::initial_stock, 0, 0};
    g.control = {0, config.spawn_x + 40, config.spawn_y - 14, 0};
    g.exit = config.exit;
    g.targets = config.targets;
    constexpr float area = 80 + 16 * std::numbers::pi_v<float>;
    g.body = {2.65F / (area * config.relative_density), config.relative_density, area, 0};
    return g;
}
ArenaState initial_arena(unsigned generation) {
    ArenaState arena;
    arena.header = {1, generation, 1, 0};
    auto& rival = arena.rivals[0];
    constexpr float x = width / 2 + fighter_distance;
    rival.actor = {x, floor_y, 0, 0};
    rival.previous = {x, floor_y, x, floor_y};
    rival.aim = {-.6F, -.8F, 0, 0};  // facing the player with raised hands, unlike the player's level guard
    rival.locomotion = {0, 0, 1, 0}; // standing on the floor
    rival.identity = {1, 1, 1, 1};
    return arena;
}
MissionConfig arena_config() {
    MissionConfig config;
    config.variant = game::MissionVariant::arena;
    config.spawn_x = width / 2 - fighter_distance;
    config.spawn_y = floor_y;
    // The snapshot keeps its layout, so targets and exit lie outside the world, where no segment or actor reaches.
    constexpr float outside = -1000;
    config.exit = {outside, outside, outside, outside};
    config.targets.fill({outside, outside, 0, 0});
    return config;
}
std::vector<std::uint32_t> arena_walls() {
    std::vector<std::uint32_t> walls(width * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) walls[y * width + x] = y >= floor_y || x == 0 || x == width - 1 ? 1U : 0U;
    return walls;
}
void reset_arena(ParticleWorld& world) {
    world.load({}, arena_walls());
    world.configure_mission(arena_config());
    world.render(1);
}
} // namespace strefa::gpu
