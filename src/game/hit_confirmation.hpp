#pragma once
#include <cstdint>

namespace strefa::game {
// Presentation only: the last tick whose hits really took HP. Not part of score, commands or recordings.
enum class HitKind : std::uint8_t { none, hit, kill };
struct HitConfirmation {
    unsigned tick{}, eliminated{}; // eliminated: targets destroyed on that tick
    HitKind kind{HitKind::none};
    // Visible life in simulation ticks (120 Hz).
    [[nodiscard]] constexpr unsigned duration() const noexcept {
        return kind == HitKind::kill ? 24U : kind == HitKind::hit ? 12U : 0U;
    }
    [[nodiscard]] constexpr bool active(unsigned now) const noexcept { return now - tick < duration(); }
};
// What a view needs to draw the last confirmation, without access to the session.
struct HitSignal {
    HitConfirmation hit;
    unsigned age{}; // ticks between the hit and the last acknowledged tick
    [[nodiscard]] constexpr bool visible() const noexcept { return age < hit.duration(); }
};
} // namespace strefa::game
