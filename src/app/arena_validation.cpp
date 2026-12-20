#include "app/diagnostic_scenarios.hpp"
#include "app/simulation_world.hpp"
#include "gpu/arena.hpp"
#include "gpu/world_impl.hpp"
#include "gpu/world_test_access.hpp"
#include "platform/texture.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// --gpu-check arena: ArenaState layout, reset, rules and drawing, and the way back to the classic mission.
namespace strefa::app {
namespace {
using game::MissionVariant;
constexpr SceneConfiguration classic_scene{true};
constexpr SceneConfiguration arena_scene{true, gpu::Scene::hourglass, 0, MissionVariant::arena};
constexpr float floor_y = gpu::height - 5, player_x = gpu::width / 2 - 14, rival_x = gpu::width / 2 + 14;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error{message};
}
auto& internals(const SimulationWorld& session) {
    return gpu::detail::WorldAccess::impl(*session);
}
gpu::ArenaState read_arena(const SimulationWorld& session) {
    auto& s = internals(session);
    gpu::ArenaState result;
    s.gl.MemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    s.gl.BindBuffer(GL_SHADER_STORAGE_BUFFER, s.buffers[6]);
    s.gl.GetBufferSubData(GL_SHADER_STORAGE_BUFFER, gpu::arena_offset, sizeof(result), &result);
    return result;
}
bool same(const gpu::ArenaState& a, const gpu::ArenaState& b) {
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}
void drain(const SimulationWorld& session) {
    glFinish();
    session->poll();
}
gpu::MissionSnapshot run(const SimulationWorld& session, int ticks, gpu::MissionInput input) {
    for (int i = 0; i < ticks; ++i) {
        require(session->step(input), "Unexpected backpressure");
        drain(session);
    }
    return session->read_mission();
}
// std430 as the driver sees it, against the C++ structures.
void check_layout(const SimulationWorld& session, std::ostream& report) {
    auto& s = internals(session);
    const auto index =
            reinterpret_cast<PFNGLGETPROGRAMRESOURCEINDEXPROC>(SDL_GL_GetProcAddress("glGetProgramResourceIndex"));
    const auto properties =
            reinterpret_cast<PFNGLGETPROGRAMRESOURCEIVPROC>(SDL_GL_GetProcAddress("glGetProgramResourceiv"));
    require(index && properties, "GL 4.3 reflection unavailable");
    const auto program = s.mission_kernels[0].id;
    const auto query = [&](GLenum kind, const char* name, GLenum property) {
        const auto id = index(program, kind, name);
        require(id != GL_INVALID_INDEX, std::string{"Reflection entry missing: "} + name);
        GLint value{-1};
        properties(program, kind, id, 1, &property, 1, nullptr, &value);
        report << name << '=' << value << '\n';
        return static_cast<std::size_t>(value);
    };
    constexpr auto rivals = gpu::arena_offset + offsetof(gpu::ArenaState, rivals);
    constexpr auto last = rivals + (gpu::arena_rivals - 1) * sizeof(gpu::ArenaActor);
    const std::array<std::pair<const char*, std::size_t>, 10> offsets{
            {{"eventBatch.header", gpu::event_offset},
             {"blastShapes[0]", gpu::blast_offset},
             {"blastHeader", gpu::blast_header_offset},
             {"arena.header", gpu::arena_offset},
             {"arena.rivals[0].actor", rivals + offsetof(gpu::ArenaActor, actor)},
             {"arena.rivals[0].previous", rivals + offsetof(gpu::ArenaActor, previous)},
             {"arena.rivals[0].aim", rivals + offsetof(gpu::ArenaActor, aim)},
             {"arena.rivals[0].locomotion", rivals + offsetof(gpu::ArenaActor, locomotion)},
             {"arena.rivals[0].identity", rivals + offsetof(gpu::ArenaActor, identity)},
             {"arena.rivals[15].identity", last + offsetof(gpu::ArenaActor, identity)}}};
    for (const auto& [name, offset] : offsets)
        require(query(GL_BUFFER_VARIABLE, name, GL_OFFSET) == offset, std::string{"C++/GLSL offset mismatch: "} + name);
    require(query(GL_SHADER_STORAGE_BLOCK, "Counters", GL_BUFFER_DATA_SIZE) == gpu::mission_buffer_size,
            "C++/GLSL block size mismatch");
    GLint bytes{};
    s.gl.BindBuffer(GL_SHADER_STORAGE_BUFFER, s.buffers[6]);
    s.gl.GetBufferParameteriv(GL_SHADER_STORAGE_BUFFER, GL_BUFFER_SIZE, &bytes);
    require(static_cast<std::size_t>(bytes) == gpu::mission_buffer_size, "Wrong size of buffer 6");
}
struct Cost {
    std::uint64_t step_dispatches{}, step_uniforms{}, render_calls{};
    bool operator==(const Cost&) const = default;
};
// Polls and fences depend on timing, so a tick is compared by dispatches and uniforms, a frame by every GL call.
Cost measure(const SimulationWorld& session) {
    Cost cost;
    for (int i = 0; i < 8; ++i) {
        drain(session);
        const auto before = session->counters();
        require(session->step(gpu::MissionInput{}), "Unexpected backpressure");
        const auto stepped = session->counters() - before;
        drain(session);
        const auto idle = session->counters();
        session->render(1);
        cost.step_dispatches += stepped.dispatches;
        cost.step_uniforms += stepped.uniform_updates;
        cost.render_calls += (session->counters() - idle).api_calls;
    }
    return cost;
}
void print(std::ostream& report, const char* name, const Cost& cost) {
    report << name << "=dispatches:" << cost.step_dispatches << ",uniforms:" << cost.step_uniforms
           << ",render_calls:" << cost.render_calls << '\n';
}
void check_start(const SimulationWorld& session, unsigned previous_epoch) {
    const auto g = session->read_mission();
    const auto a = read_arena(session);
    require(g.status[0] == 1 && g.status[1] > previous_epoch && g.status[2] == 0, "Arena is not a new generation");
    require(g.actor[0] == player_x && g.actor[1] == floor_y, "Wrong player start");
    require(a.header == std::array<std::uint32_t, 4>{1, g.status[1], 1, 0}, "Wrong arena header");
    const auto active = std::ranges::count_if(a.rivals, [](const auto& r) { return r.identity[2] != 0; });
    const auto& rival = a.rivals[0];
    require(active == 1 && rival.identity[0] == 1 && rival.identity[1] == 1 && rival.identity[2] == 1,
            "Expected only rival ID 1 in its first life");
    require(rival.actor[0] == rival_x && rival.actor[1] == floor_y && rival.aim[0] < 0, "Wrong rival start");
    const auto& state = session->gameplay().state();
    require(session->gameplay().variant() == MissionVariant::arena && state.score == 0 && !state.finished,
            "Arena inherits classic rules");
    const auto walls = session->read_terrain();
    for (int y = 0; y < gpu::height; ++y)
        for (int x = 1; x < gpu::width - 1; ++x)
            require((walls[static_cast<std::size_t>(y * gpu::width + x)] != 0) == (y >= gpu::height - 5),
                    "The ring is not empty above a solid floor");
}
void check_rules(const SimulationWorld& session, std::ostream& report) {
    const auto before = read_arena(session);
    const auto terrain = session->read_terrain();
    auto g = run(session, 30, {});
    require(std::abs(g.actor[0] - player_x) < .01F && std::abs(g.actor[1] - floor_y) < .01F, "Player does not stand");
    // Every weapon button for two reload times: no command, no resource, no projectile, no terrain damage.
    constexpr unsigned weapons = gpu::mission_buttons_mask & ~static_cast<unsigned>(gpu::jump | gpu::jet);
    g = run(session, 240, {0, rival_x, floor_y - 12, weapons});
    const auto& state = session->gameplay().state();
    require(g.inventory[0] == game::rifle_magazine && g.inventory[1] == game::initial_stock && g.inventory[2] == 0
                    && g.inventory[3] == 0 && session->gameplay().pending() == 0,
            "Weapon input reached the arena");
    require(g.counts[0] == 0 && g.counts[1] == 0 && session->read_terrain() == terrain, "Arena terrain changed");
    // Aim, jump, jetpack and both walls; the classic targets and exit are passed on the way.
    g = run(session, 1, {0, 0, floor_y - 12, 0});
    require(g.aim[0] < -.9F, "Player does not aim");
    float jump_top = floor_y, jet_top = floor_y;
    for (int i = 0; i < 60; ++i)
        jump_top = std::min(jump_top, run(session, 1, {0, 0, 170, i == 0 ? gpu::jump : 0U}).actor[1]);
    for (int i = 0; i < 60; ++i) jet_top = std::min(jet_top, run(session, 1, {0, 0, 170, gpu::jet}).actor[1]);
    require(jump_top < floor_y - 10 && jet_top < floor_y - 10, "Jump or jetpack does not work");
    run(session, 240, {});
    const float left = run(session, 600, {-1, 0, 170, 0}).actor[0];
    const float right = run(session, 1200, {1, 319, 170, 0}).actor[0];
    report << "jump_top=" << jump_top << "\njet_top=" << jet_top << "\nleft=" << left << "\nright=" << right << '\n';
    require(left < 40 && right > gpu::width - 40, "The walking lane is blocked");
    require(!state.finished && state.score == 0, "Classic score or exit works in the arena");
    require(same(before, read_arena(session)), "The standing rival changed");
}
// Frames as Application submits them: the mission view moves the arena, the laboratory view only shows it.
void check_views(SimulationWorld& session, std::ostream& report) {
    SimulationFrame mission, laboratory;
    mission.focused = laboratory.focused = laboratory.laboratory = true;
    mission.elapsed = laboratory.elapsed = .05;
    const auto frames = [&](SimulationFrame frame, int count) {
        unsigned ticks = 0;
        for (int i = 0; i < count; ++i) {
            ticks += session.advance(frame).ticks;
            drain(session);
        }
        return ticks;
    };
    const auto use_tools = [&] {
        auto frame = laboratory;
        frame.stroke = gpu::Stroke{60, 100, 80, 100, 4, gpu::Material::wall};
        frame.single_step = true;
        session.detonate({0, 100, gpu::height - 5, 20, 70});
        return frames(frame, 1);
    };
    session.reset(arena_scene);
    require(frames(mission, 4) > 0, "The mission view does not run the arena");
    const auto state = session->read_mission();
    const auto fighters = read_arena(session);
    const auto terrain = session->read_terrain();
    const auto epoch = session.scene_epoch();
    require(use_tools() + frames(laboratory, 10) == 0, "The laboratory runs the arena in the background");
    auto paused = laboratory;
    paused.paused = paused.single_step = true;
    require(frames(paused, 2) == 0, "The laboratory steps the arena");
    const auto kept = session->read_mission();
    require(std::memcmp(&state, &kept, sizeof(state)) == 0 && same(read_arena(session), fighters)
                    && session->read_terrain() == terrain && session.scene_epoch() == epoch,
            "The laboratory changed or reset the arena");
    require(frames(mission, 4) > 0 && session->read_terrain() == terrain && session->read_mission().counts[0] == 0,
            "A laboratory tool acted after the return to the mission view");

    // No recording of the arena, and no arena while recording; a refusal neither resets nor ends anything.
    const auto untouched = [&](auto&& action) {
        const auto before = session->read_mission();
        const auto reset_count = session.scene_epoch();
        const auto scene = session.scene();
        const bool recording = session.recording();
        const auto refused = action();
        const auto after = session->read_mission();
        return !refused && !refused.error().empty() && std::memcmp(&before, &after, sizeof(before)) == 0
            && session.scene_epoch() == reset_count && session.scene().variant == scene.variant
            && session.recording() == recording;
    };
    require(untouched([&] { return session.begin_recording(); }) && !session.recording(), "The arena can be recorded");
    require(session.request(classic_scene) && session.begin_recording() && session.recording(),
            "The classic mission cannot be recorded");
    frames(mission, 2);
    require(untouched([&] { return session.request(arena_scene); }) && session.recording(),
            "The arena opens during a recording");
    session.finish_recording();
    require(session.request(arena_scene) && session.scene().arena(), "The arena stays blocked after a recording");

    // An ordinary scene gets its tools back.
    require(session.request({false, gpu::Scene::empty}).has_value(), "Cannot leave the arena");
    const auto empty = session->read_terrain();
    require(use_tools() + frames(laboratory, 4) > 0 && session->read_terrain() != empty
                    && internals(session).explosions.flash(session->metrics().steps) > 0,
            "The laboratory tools do not return");
    report << "views_and_recording=passed\n";
}
using Image = std::vector<std::uint8_t>;
Image draw(const SimulationWorld& session, gpu::RenderStage stage) {
    auto& renderer = internals(session).renderer;
    renderer.stage = stage;
    session->render(1);
    auto image = renderer.read_image();
    renderer.stage = gpu::RenderStage::complete;
    return image;
}
struct Difference {
    unsigned inside{}, outside{};
    double red{}, green{}; // sums of `a` over the changed pixels inside the rectangles
};
// Pixels that differ, inside and outside the rectangles of the fighters standing at the given x.
Difference compare(const SimulationWorld& session, const Image& a, const Image& b, std::initializer_list<float> xs) {
    const auto& renderer = internals(session).renderer;
    const int w = renderer.render_width(), h = renderer.render_height();
    const float scale = static_cast<float>(w) / gpu::width;
    Difference result;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto i = static_cast<std::size_t>(y * w + x) * 4;
            if (std::abs(a[i] - b[i]) + std::abs(a[i + 1] - b[i + 1]) + std::abs(a[i + 2] - b[i + 2]) <= 6) continue;
            const float wx = static_cast<float>(x) / scale, wy = static_cast<float>(y) / scale;
            const bool inside = wy > floor_y - 24 && wy < floor_y + 4
                             && std::ranges::any_of(xs, [&](float fx) { return std::abs(wx - fx) < 12; });
            ++(inside ? result.inside : result.outside);
            if (inside) {
                result.red += a[i];
                result.green += a[i + 1];
            }
        }
    return result;
}
void check_image(SimulationWorld& session, const std::filesystem::path& output, std::ostream& report) {
    for (const auto stage : {gpu::RenderStage::complete, gpu::RenderStage::reference}) {
        const std::string name = stage == gpu::RenderStage::reference ? "reference" : "complete";
        session.reset(arena_scene);
        const auto fighters = draw(session, stage);
        if (stage == gpu::RenderStage::complete) session->save_image(output / "arena.bmp");
        auto state = read_arena(session);
        // Without the active header the same pass draws both weapons, so the arena image must lack them.
        state.header[0] = 0;
        internals(session).upload(6, gpu::arena_offset, sizeof(state), &state);
        const auto armed = draw(session, stage);
        const auto player_weapon = compare(session, armed, fighters, {player_x}).inside;
        const auto rival_weapon = compare(session, armed, fighters, {rival_x}).inside;
        report << name << "_hidden_weapon_pixels=" << player_weapon << ',' << rival_weapon << '\n';
        require(player_weapon > 20 && rival_weapon > 20, name + ": the arena draws a weapon");
        state.header[0] = 1;
        state.rivals[0].identity[2] = 0;
        internals(session).upload(6, gpu::arena_offset, sizeof(state), &state);
        const auto alone = draw(session, stage);
        session->load({}, gpu::arena_walls());
        const auto empty = draw(session, stage);
        const auto rival = compare(session, fighters, alone, {rival_x});
        const auto player = compare(session, alone, empty, {player_x});
        report << name << "_rival_pixels=" << rival.inside << '/' << rival.outside << '\n'
               << name << "_player_pixels=" << player.inside << '/' << player.outside << '\n';
        require(rival.inside > 200 && rival.outside == 0, name + ": the active rival is not drawn exactly once");
        // Targets, health bars, exit and weapon effects would all lie outside the player's rectangle.
        require(player.inside > 200 && player.outside == 0, name + ": something besides the fighters is drawn");
        require(rival.red / rival.green > 1.5 * player.red / player.green, name + ": the outfits do not contrast");
    }
}
} // namespace
std::expected<void, std::string> validate_arena(const std::filesystem::path& assets,
                                                const std::filesystem::path& output,
                                                const gpu::ExecutionOptions& execution) {
    try {
        std::filesystem::create_directories(output);
        std::ofstream report{output / "gpu-arena-tests.txt"};
        auto parts = platform::Texture::load_bmp(assets / "actors/parts.bmp");
        auto weapons = platform::Texture::load_bmp(assets / "weapons/weapons.bmp");
        require(parts && weapons, "Missing actor textures");
        gpu::ProfileOptions profile;
        profile.collect = true;
        profile.gpu_timers = false;
        SimulationWorld session;
        if (auto opened = session.open(assets / "shaders", execution, profile, classic_scene); !opened) return opened;
        session->set_actor_textures(parts->id(), weapons->id(), weapons->width(), weapons->height());
        session->set_vfx_options({gpu::VfxQuality::off, false});

        check_layout(session, report);
        require(same(read_arena(session), {}), "Classic mission activates the arena");
        // The first run also looks up uniform locations once; the next two must agree before they are a reference.
        session.reset(classic_scene);
        measure(session);
        session.reset(classic_scene);
        const auto classic = measure(session);
        session.reset(classic_scene);
        const auto repeated = measure(session);
        print(report, "classic", classic);
        print(report, "classic_repeated", repeated);
        require(repeated == classic, "The GL call counts of the classic mission do not repeat");
        // The ring holds no liquid, so its tick is compared with a classic mission in the same empty scene.
        session->load({}, gpu::arena_walls());
        session->configure_mission({});
        const auto empty_classic = measure(session);

        auto epoch = session->read_mission().status[1];
        session.reset(arena_scene);
        check_start(session, epoch);
        const auto arena = measure(session);
        report << "dispatches_per_tick=" << classic.step_dispatches / 8 << "->" << arena.step_dispatches / 8
               << "\ndispatches_per_tick_empty_scene=" << empty_classic.step_dispatches / 8
               << "\nrender_calls_per_frame=" << classic.render_calls / 8 << "->" << arena.render_calls / 8 << '\n';
        require(arena.step_dispatches == empty_classic.step_dispatches
                        && arena.step_dispatches <= classic.step_dispatches,
                "The arena adds passes");
        check_rules(session, report);

        // F5 repeats the selected variant from the start in a new generation.
        epoch = session->read_mission().status[1];
        session.reset(session.scene());
        check_start(session, epoch);
        check_image(session, output, report);
        check_views(session, report);

        // Both ways out clear the activation; the classic mission then costs exactly what it did before.
        session.reset(arena_scene);
        session.reset({false, gpu::Scene::empty});
        require(same(read_arena(session), {}), "A laboratory scene keeps the arena active");
        session.reset(arena_scene);
        session.reset(classic_scene);
        require(same(read_arena(session), {}), "The classic mission keeps the arena active");
        const auto& state = session->gameplay().state();
        require(session->gameplay().variant() == MissionVariant::classic && state.score == 0
                        && state.hp == std::array<unsigned, 3>{3, 3, 3}
                        && session->read_mission().exit == gpu::MissionConfig{}.exit,
                "Classic rules are not restored");
        const auto returned = measure(session);
        print(report, "classic_after_arena", returned);
        require(returned == classic, "The classic mission makes additional GL calls after the arena");
        require(glGetError() == GL_NO_ERROR, "OpenGL error in the arena check");
        report << "arena=passed\n";
        return {};
    } catch (const std::exception& e) {
        return std::unexpected{std::string{"Arena check: "} + e.what()};
    }
}
} // namespace strefa::app
