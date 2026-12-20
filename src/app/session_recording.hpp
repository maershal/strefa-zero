#pragma once
#include "gpu/world.hpp"

#include <expected>
#include <variant>

namespace strefa::app {
struct SceneConfiguration {
    bool mission{};
    gpu::Scene laboratory{gpu::Scene::hourglass};
    unsigned thermal_scene{};
    game::MissionVariant variant{game::MissionVariant::classic}; // used with mission only
    [[nodiscard]] bool arena() const noexcept { return mission && variant == game::MissionVariant::arena; }
    // Entry of the laboratory scene list: the mission follows the laboratory scenes.
    [[nodiscard]] int list_index() const noexcept {
        return mission ? static_cast<int>(gpu::scene_ids.size()) : static_cast<int>(laboratory);
    }
    [[nodiscard]] static SceneConfiguration from_list(int index) noexcept {
        if (index == static_cast<int>(gpu::scene_ids.size())) return {true};
        return {false, static_cast<gpu::Scene>(index)};
    }
};
using SessionCommand =
        std::variant<SceneConfiguration, gpu::Stroke, gpu::MissionInput, gpu::ThermalOptions, gpu::ThermalBrush>;
// Optional input recording, independent of presentation frequency and GPU
// snapshots. A recording starts with an explicit scene reset.
class SessionRecording {
public:
    static constexpr std::size_t capacity = 65536;
    void begin(gpu::ThermalOptions initial = {});
    void append(SessionCommand);
    bool active() const noexcept { return active_; }
    bool overflowed() const noexcept { return overflow_; }
    std::expected<void, std::string> save(const std::filesystem::path&, const gpu::ExecutionOptions&,
                                          const gpu::ProfileOptions&) const;
    static std::expected<std::vector<SessionCommand>, std::string>
    load(const std::filesystem::path&, const gpu::ExecutionOptions&, const gpu::ProfileOptions&);

private:
    bool active_{}, overflow_{};
    gpu::ThermalOptions initial_{};
    std::vector<SessionCommand> commands_;
};
} // namespace strefa::app
