#pragma once
#include "app/simulation_world.hpp"
#include "ui/gpu_laboratory.hpp"

#include <filesystem>
#include <string>

// Recording buttons of the GPU laboratory. Both return the message shown to the player.
namespace strefa::app {
// Saves into a new folder under `root`, remembers its session.txt in `last` and, with `finish`, ends the recording.
std::string save_session(SimulationWorld&, const std::filesystem::path& root, std::filesystem::path& last, bool finish);
std::string replay_session(SimulationWorld&, const std::filesystem::path& last, ui::GpuControls&);
} // namespace strefa::app
