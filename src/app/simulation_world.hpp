#pragma once
#include "app/session_recording.hpp"
#include "game/input.hpp"
#include "gpu/world.hpp"
#include "sim/fixed_clock.hpp"

#include <cstdint>
#include <deque>

namespace strefa::app {
struct SimulationFrame {
    game::TickInput controls;
    std::optional<gpu::Stroke> stroke;
    double elapsed{};
    bool focused{}, paused{}, single_step{}, scripted{};
    gpu::ThermalBrush thermal_brush{};
    bool laboratory{}; // laboratory view: the arena is a still preview there
};
struct SimulationSubmission {
    unsigned ticks{};
    double cpu_ms{}, render_ms{};
};
// One active scene and scheduler for both presentation views. The underlying
// world owns a device, program library, renderer and asynchronous readback ring.
class SimulationWorld {
    using Clock = sim::FixedStepClock<120, 4, 2147483647>;

public:
    static constexpr double tick_seconds = Clock::tick_seconds;
    // The shipped game passes sim::interactive_clock; validation keeps the exact backlog.
    explicit SimulationWorld(sim::ClockPolicy policy = sim::exact_clock) noexcept : clock_{policy} {}
    std::expected<void, std::string> open(const std::filesystem::path&, const gpu::ExecutionOptions&,
                                          const gpu::ProfileOptions&, SceneConfiguration initial,
                                          const std::filesystem::path& shader_cache = {},
                                          std::shared_ptr<gpu::RenderDevice> device = {});
    void reset(SceneConfiguration);
    // As reset(), but refuses the arena while recording: v1-v3 cannot store it. A refusal changes nothing.
    [[nodiscard]] std::expected<void, std::string> request(SceneConfiguration);
    // Releases the world after a failure; the next open() creates a new one.
    void close();
    void set_thermal_options(gpu::ThermalOptions);
    void suspend();
    [[nodiscard]] std::expected<void, std::string> begin_recording(); // refused in the arena, without a reset
    void finish_recording() { recording_ = SessionRecording{}; }
    bool recording() const noexcept { return recording_.active(); }
    std::expected<void, std::string> save_recording(const std::filesystem::path&) const;
    std::expected<void, std::string> replay_recording(const std::filesystem::path&);
    SimulationSubmission advance(const SimulationFrame&);
    // Laboratory Detonator: queued in click order and handed to the world by advance(). Ignored while recording,
    // since recordings v1-v3 have no explosion entry, and in the arena.
    void detonate(const gpu::Explosion&);
    gpu::ParticleWorld* operator->() const noexcept { return world_.get(); }
    gpu::ParticleWorld& operator*() const noexcept { return *world_; }
    explicit operator bool() const noexcept { return bool(world_); }
    SceneConfiguration scene() const noexcept { return scene_; }
    const auto& clock() const noexcept { return clock_; }
    unsigned creations() const noexcept { return creations_; }
    // Changes on every reset(), i.e. whenever a scene starts again.
    unsigned scene_epoch() const noexcept { return scene_epoch_; }

private:
    std::unique_ptr<gpu::ParticleWorld> world_;
    SceneConfiguration scene_;
    Clock clock_;
    game::InputBuffer input_;
    unsigned creations_{}, scene_epoch_{};
    bool pending_single_step_{};
    SessionRecording recording_;
    gpu::ThermalBrush thermal_brush_;
    bool thermal_pending_{};
    std::deque<gpu::Explosion> detonations_; // waiting for room in the world's explosion queue
    std::uint32_t explosion_id_{};           // last ID given in this world generation
};
} // namespace strefa::app
