#include "app/recording_actions.hpp"

#include <SDL3/SDL_timer.h>

namespace strefa::app {
std::string start_session(SimulationWorld& simulation) {
    const auto begun = simulation.begin_recording();
    return begun ? std::string{} : begun.error();
}
std::string discard_session(SimulationWorld& simulation) {
    simulation.finish_recording();
    return "Zakończono nagrywanie bez zapisu.";
}
std::string save_session(SimulationWorld& simulation, const std::filesystem::path& root, std::filesystem::path& last,
                         bool finish) {
    const auto folder = root / ("gpu-" + std::to_string(SDL_GetTicksNS()));
    if (const auto saved = simulation.save_recording(folder); !saved)
        return finish ? saved.error() + "\nNagranie nadal trwa. Spróbuj ponownie lub wybierz „Zakończ bez zapisu”."
                      : saved.error();
    last = folder / "session.txt";
    if (finish) simulation.finish_recording();
    return (finish ? "Zapisano i zakończono nagranie w katalogu profilu: " : "Zapisano nagranie w katalogu profilu: ")
         + folder.filename().string();
}
std::string replay_session(SimulationWorld& simulation, const std::filesystem::path& last, ui::GpuControls& controls) {
    if (last.empty()) return "Najpierw zapisz nagranie w tej sesji.";
    if (const auto replayed = simulation.replay_recording(last); !replayed) return replayed.error();
    controls.paused = true;
    controls.scene = simulation.scene().list_index();
    return "Odtworzono nagranie. Scena jest zatrzymana.";
}
} // namespace strefa::app
