cmake_minimum_required(VERSION 3.28)
project(StrefaZero VERSION 0.7.0 LANGUAGES C CXX)

include(CTest)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Keep build trees and installed bundles relocatable, including bundled SDL.
    set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)
    set(CMAKE_INSTALL_RPATH "$ORIGIN")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("/std:c++23preview" STREFA_MSVC_CPP23_MODE)
    if(STREFA_MSVC_CPP23_MODE)
        # Some CMake/MSVC releases still map cxx_std_23 to the broader latest mode.
        set(CMAKE_CXX23_STANDARD_COMPILE_OPTION "/std:c++23preview")
        set(CMAKE_CXX23_EXTENSION_COMPILE_OPTION "/std:c++23preview")
    endif()
endif()

option(STREFA_BUILD_APP "Build the SDL3 / OpenGL application" ON)
option(STREFA_WARNINGS_AS_ERRORS "Treat project warnings as errors" OFF)
option(STREFA_EXPERIMENTAL_REFLECTION "Build an isolated C++26 reflection probe" OFF)
# Z01 addendum: CPU microbenchmark of the two PBF passes (experiments/, not the CPU reference model; never installed).
option(STREFA_EXPERIMENT_PBF_CPU "Build the CPU PBF microbenchmark StrefaPbfCpuBench" OFF)
# OFF only for the QA symbol count of scripts/check_architecture.py: LTO inlines and drops symbols unpredictably.
option(STREFA_IPO "Link Release targets with interprocedural optimization when supported" ON)
# Tracy zones (CPU and GPU): developer builds only (presets `dev`, `linux-dev`); OFF leaves no Tracy symbol in any binary.
option(STREFA_TRACY "Build the Tracy profiler client and its zones (developer builds only)" OFF)
set(STREFA_DOWNLOAD_CACHE "" CACHE PATH "Optional directory with pinned dependency archives")
set(STREFA_SANITIZE "" CACHE STRING "GCC/Clang sanitizers, comma-separated: address, undefined, thread")
# Only stretches the TIMEOUT of `graphics` tests (nightly Mesa run) and, through the environment variable of the
# same name, the in-app deadline of gpu.mission_ui; result checks stay the same.
set(STREFA_GPU_TIMEOUT_SCALE 1 CACHE STRING "Integer multiplier for the TIMEOUT of graphics tests")
# The same bound as app::gpu_timeout_scale(), so the CTest TIMEOUT and the in-app deadline always scale together.
if(NOT STREFA_GPU_TIMEOUT_SCALE MATCHES "^[1-9][0-9]*$" OR STREFA_GPU_TIMEOUT_SCALE GREATER 100)
    message(FATAL_ERROR "STREFA_GPU_TIMEOUT_SCALE musi być liczbą całkowitą od 1 do 100.")
endif()

# Sanitizers apply to every target, so the whole process (including fetched dependencies) is instrumented.
if(STREFA_SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "STREFA_SANITIZE jest obsługiwane tylko przez GCC i Clang.")
    endif()
    string(REPLACE "," ";" strefa_sanitizers "${STREFA_SANITIZE}")
    foreach(strefa_sanitizer IN LISTS strefa_sanitizers)
        if(NOT strefa_sanitizer MATCHES "^(address|undefined|thread)$")
            message(FATAL_ERROR "Nieznany sanitizer w STREFA_SANITIZE: '${strefa_sanitizer}' "
                                "(dozwolone: address, undefined, thread).")
        endif()
    endforeach()
    if("thread" IN_LIST strefa_sanitizers AND "address" IN_LIST strefa_sanitizers)
        message(FATAL_ERROR "STREFA_SANITIZE: thread nie łączy się z address.")
    endif()
    add_compile_options(-fsanitize=${STREFA_SANITIZE} -fno-omit-frame-pointer -D_GLIBCXX_ASSERTIONS)
    add_link_options(-fsanitize=${STREFA_SANITIZE})
    if("undefined" IN_LIST strefa_sanitizers)
        add_compile_options(-fno-sanitize-recover=undefined)
    endif()
endif()

include(cmake/Dependencies.cmake)
add_library(strefa_options INTERFACE)
target_compile_features(strefa_options INTERFACE cxx_std_23)
# Explicit floating-point model: GCC contracts a*b+c into FMA by default in C++ and would change
# sim.golden_master hashes as soon as -march enables FMA.
target_compile_options(strefa_options INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:/W4;/permissive-;/utf-8;/Zc:__cplusplus;/fp:precise>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall;-Wextra;-Wpedantic;-ffp-contract=off>)
if(STREFA_WARNINGS_AS_ERRORS)
    target_compile_options(strefa_options INTERFACE
        $<$<CXX_COMPILER_ID:MSVC>:/WX>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>)
endif()

if(STREFA_TRACY)
    target_compile_definitions(strefa_options INTERFACE STREFA_TRACY=1)
    target_link_libraries(strefa_options INTERFACE Tracy::TracyClient)
    # A package must never ship the profiler client, which listens on a TCP port.
    install(CODE "message(FATAL_ERROR \"Pakiet nie może powstać z STREFA_TRACY=ON (kompilacja deweloperska).\")")
endif()

add_library(strefa_core STATIC src/core/settings.cpp)
target_include_directories(strefa_core PUBLIC src)
target_link_libraries(strefa_core PUBLIC strefa_options)

add_library(strefa_storage STATIC src/platform/settings_store.cpp)
target_link_libraries(strefa_storage PUBLIC strefa_core)

find_package(Threads REQUIRED)
add_library(strefa_sim STATIC src/sim/world.cpp src/sim/thermal.cpp src/sim/liquids.cpp
    src/sim/air.cpp src/sim/reactions.cpp src/sim/motion.cpp src/sim/scenes.cpp src/sim/recording.cpp src/sim/laboratory.cpp src/sim/pressure.cpp
    src/sim/fixtures.cpp)
target_include_directories(strefa_sim PUBLIC src)
target_link_libraries(strefa_sim PUBLIC strefa_options Threads::Threads)

add_library(strefa_gameplay STATIC src/game/gameplay_session.cpp)
target_include_directories(strefa_gameplay PUBLIC src)
target_link_libraries(strefa_gameplay PUBLIC strefa_options)

# CLI options and session recordings; SDL/GL-free so CPU tests can link it.
add_library(strefa_launch STATIC src/app/launch_options.cpp src/app/scene_ids.cpp src/app/session_recording.cpp)
target_link_libraries(strefa_launch PUBLIC strefa_core strefa_gameplay)
# Scene list, statistics and CSV rows of StrefaQA --scene-benchmark: QA code, SDL-free so the CPU tests (also
# core-only) link it.
add_library(strefa_benchmark_report STATIC src/app/benchmark_report.cpp)
target_link_libraries(strefa_benchmark_report PUBLIC strefa_launch)
target_include_directories(strefa_benchmark_report PUBLIC src)

# Input buffer and HUD actor state: no CPU model, only the project options (-ffp-contract=off / /fp:precise and,
# with STREFA_WARNINGS_AS_ERRORS, -Werror / /WX) that strefa_sim used to bring in transitively.
add_library(strefa_input STATIC src/game/input.cpp)
target_include_directories(strefa_input PUBLIC src)
target_link_libraries(strefa_input PUBLIC strefa_options)
add_executable(strefa_physics src/tools/physics_runner.cpp)
target_link_libraries(strefa_physics PRIVATE strefa_sim)
# CPU side of StrefaQA --gpu-thermal-conformance (QA code on the CPU oracle only, so core-only builds test it too).
add_library(strefa_conformance STATIC src/app/thermal_conformance.cpp)
target_link_libraries(strefa_conformance PUBLIC strefa_sim)
set_target_properties(strefa_physics PROPERTIES OUTPUT_NAME StrefaPhysics)
install(TARGETS strefa_physics RUNTIME DESTINATION . COMPONENT StrefaRuntime)

if(STREFA_EXPERIMENTAL_REFLECTION)
    include(cmake/Reflection.cmake)
endif()
if(STREFA_EXPERIMENT_PBF_CPU)
    add_executable(strefa_pbf_cpu_bench experiments/pbf_cpu_bench.cpp)
    target_link_libraries(strefa_pbf_cpu_bench PRIVATE strefa_options Threads::Threads)
    set_target_properties(strefa_pbf_cpu_bench PROPERTIES OUTPUT_NAME StrefaPbfCpuBench)
endif()

if(STREFA_BUILD_APP)
    find_package(OpenGL REQUIRED)

    add_library(strefa_imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
    target_include_directories(strefa_imgui SYSTEM PUBLIC
        ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
    target_link_libraries(strefa_imgui PUBLIC SDL3::SDL3 PRIVATE OpenGL::GL)
    target_compile_features(strefa_imgui PUBLIC cxx_std_17)

    add_library(strefa_platform STATIC src/platform/window.cpp src/platform/texture.cpp src/platform/gl_debug.cpp)
    target_link_libraries(strefa_platform PUBLIC strefa_core SDL3::SDL3 PRIVATE OpenGL::GL)
    if(WIN32)
        target_link_libraries(strefa_platform PRIVATE dwmapi) # Window::shell_state (DWMWA_CLOAKED)
    endif()
    add_library(strefa_gpu STATIC src/gpu/lighting_system.cpp src/gpu/thermal_system.cpp src/gpu/vfx_pool.cpp src/gpu/fluid_quality.cpp src/gpu/event_ring.cpp src/gpu/explosion_system.cpp src/gpu/arena.cpp src/gpu/shader_library.cpp src/gpu/compute_kernels.cpp src/gpu/scene_renderer.cpp src/gpu/world.cpp src/gpu/mission_route.cpp src/gpu/upload_ring.cpp src/gpu/readback_ring.cpp)
    target_link_libraries(strefa_gpu PUBLIC strefa_core strefa_gameplay PRIVATE SDL3::SDL3 OpenGL::GL)
    foreach(shader presentation_prepare_birth.comp lighting_materials.comp lighting_probe.comp lighting_apply.frag lighting_bloom.frag lighting_common.glsl lighting_events.comp lighting_field.comp lighting_jfa.comp lighting_post.frag lighting_shadow.comp lighting_thermal.comp lighting_visibility.glsl presentation_birth.glsl presentation_field.vert presentation_field.frag presentation_moisture.comp thermal_events.comp thermal.comp thermal_common.glsl materials.glsl thermal_reduce.comp thermal_condense.comp thermal_gate.comp thermal_draw.frag vfx_field_command.comp vfx_field.vert vfx_common.glsl vfx_init.comp vfx_prepare.comp vfx_update.comp vfx_events.comp vfx_water.comp vfx_finish.comp vfx_draw.vert vfx_draw.frag vfx_canvas.frag liquid_sampling.glsl render_probe.comp scene_common.glsl render_terrain.glsl scene_background.frag scene_terrain.frag liquid_filter.frag liquid_thickness.comp reference_liquid_splat.vert reference_liquid_splat.frag reference_liquid_surface.frag world_protocol.glsl soldier_pose.glsl soldier_hit.glsl mission.comp mission_state.glsl mission.vert mission.frag coupling.comp body_terrain.glsl neighbors.comp particle_storage.glsl granular.comp granular.vert granular.frag particle_common.glsl liquids.comp liquid_splat.vert liquid_splat.frag liquid_surface.vert liquid_surface.frag)
        configure_file(assets/shaders/${shader} assets/shaders/${shader} COPYONLY)
    endforeach()

    configure_file(cmake/build_info.hpp.in generated/build_info.hpp @ONLY)
    add_library(strefa_ui STATIC src/ui/session.cpp src/ui/menu.cpp src/ui/shader_progress.cpp src/ui/laboratory.cpp src/ui/mission_hud.cpp src/ui/gpu_laboratory.cpp)
    target_link_libraries(strefa_ui PUBLIC strefa_core strefa_sim strefa_input PRIVATE strefa_imgui strefa_platform)
    target_include_directories(strefa_ui PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

    add_library(strefa_app STATIC src/app/application.cpp src/app/gpu_startup.cpp src/app/entry.cpp src/app/simulation_world.cpp src/app/recording_actions.cpp
        src/app/window_test.cpp)
    target_link_libraries(strefa_app PUBLIC
        strefa_launch strefa_platform strefa_storage strefa_ui strefa_imgui strefa_gpu OpenGL::GL)
    target_include_directories(strefa_app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    # Validations, benchmarks and profiles: linked only into StrefaQA.
    add_library(strefa_diagnostics STATIC src/gpu/validation.cpp src/gpu/brush_validation.cpp src/gpu/explosion_validation.cpp src/gpu/lab_blast_validation.cpp src/gpu/weapons_validation.cpp src/gpu/liquid_validation.cpp src/gpu/flow_validation.cpp src/gpu/mission_validation.cpp src/gpu/profiling.cpp src/gpu/thermal_benchmark.cpp src/gpu/stabilization_profile.cpp src/gpu/cost_profile.cpp src/gpu/work_validation.cpp src/gpu/hot_validation.cpp src/gpu/transport_validation.cpp src/gpu/readback_validation.cpp src/gpu/execution_validation.cpp src/gpu/neighbor_validation.cpp src/gpu/coupling_validation.cpp src/gpu/coupling_replay.cpp src/gpu/coupling_bitwise.cpp src/gpu/thermal_bits.cpp src/gpu/kiln_validation.cpp src/gpu/thermal_gate_benchmark.cpp src/gpu/iteration_sweep.cpp src/gpu/pbf_access_validation.cpp src/gpu/cost_model.cpp src/gpu/synthetic_passes.cpp src/gpu/profile_samples.cpp src/app/diagnostic_scenarios.cpp src/app/thermal_validation.cpp src/app/arena_validation.cpp src/app/shader_cache_validation.cpp src/app/window_scenarios.cpp src/app/qa_window_scripts.cpp src/app/scene_benchmark_run.cpp)
    target_link_libraries(strefa_diagnostics PUBLIC strefa_app strefa_gpu strefa_conformance strefa_benchmark_report PRIVATE SDL3::SDL3 OpenGL::GL)
    target_include_directories(strefa_diagnostics PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

    add_executable(strefa_zero WIN32 src/main.cpp)
    target_link_libraries(strefa_zero PRIVATE strefa_app)
    set_target_properties(strefa_zero PROPERTIES OUTPUT_NAME StrefaZero)
    # Shader-only edits must reach the running app even when no C++ link is needed.
    add_custom_target(strefa_runtime_assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:strefa_zero>/assets)
    add_dependencies(strefa_zero strefa_runtime_assets)
    add_executable(strefa_qa src/tools/qa_main.cpp src/tools/renderdoc_capture.cpp)
    target_include_directories(strefa_qa SYSTEM PRIVATE ${STREFA_RENDERDOC_INCLUDE_DIR})
    target_link_libraries(strefa_qa PRIVATE strefa_diagnostics SDL3::SDL3 ${CMAKE_DL_LIBS})
    set_target_properties(strefa_qa PROPERTIES OUTPUT_NAME StrefaQA)
    # StrefaQA runs next to StrefaZero and reuses its assets and SDL runtime.
    add_dependencies(strefa_qa strefa_zero)
    add_custom_command(TARGET strefa_zero POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:strefa_zero>
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:strefa_zero>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/licenses $<TARGET_FILE_DIR:strefa_zero>/licenses)
    install(TARGETS strefa_zero SDL3-shared
        RUNTIME DESTINATION . COMPONENT StrefaRuntime
        LIBRARY DESTINATION . COMPONENT StrefaRuntime)
    install(DIRECTORY assets licenses DESTINATION . COMPONENT StrefaRuntime)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        install(FILES docs/LINUX_WSL.md DESTINATION . RENAME README.md COMPONENT StrefaRuntime)
        install(PROGRAMS scripts/run.sh DESTINATION . COMPONENT StrefaRuntime)
        install(FILES scripts/linux-env.sh DESTINATION . COMPONENT StrefaRuntime)
    else()
        install(FILES docs/QUICKSTART.md DESTINATION . RENAME README.md COMPONENT StrefaRuntime)
    endif()
endif()

if(BUILD_TESTING)
    # CPU tests: one category label (unit/physics/determinism/golden), `slow` for runs that take
    # >10 s on a desktop, and PROCESSORS = the worker threads the test starts, so `ctest -j` does not
    # oversubscribe the runner. Instrumented builds only stretch the time limit (TSan x4, ASan/UBSan x2);
    # every result check and tolerance stays the same.
    set(strefa_test_timeout_scale 1)
    if("thread" IN_LIST strefa_sanitizers)
        set(strefa_test_timeout_scale 4)
    elseif(STREFA_SANITIZE)
        set(strefa_test_timeout_scale 2)
    endif()
    function(strefa_add_cpu_test test_name test_target test_labels)
        cmake_parse_arguments(PARSE_ARGV 3 test "" "PROCESSORS" "ARGS")
        add_test(NAME ${test_name} COMMAND ${test_target} ${test_ARGS})
        set(test_timeout 120)
        if("slow" IN_LIST test_labels)
            set(test_timeout 300)
        endif()
        math(EXPR test_timeout "${test_timeout} * ${strefa_test_timeout_scale}")
        set_tests_properties(${test_name} PROPERTIES LABELS "${test_labels}" TIMEOUT ${test_timeout})
        if(test_PROCESSORS)
            set_tests_properties(${test_name} PROPERTIES PROCESSORS ${test_PROCESSORS})
        endif()
    endfunction()

    add_executable(strefa_lighting_tests tests/lighting_tests.cpp)
    target_link_libraries(strefa_lighting_tests PRIVATE strefa_launch)
    strefa_add_cpu_test(graphics.lighting_contract strefa_lighting_tests unit)
    add_executable(strefa_launch_options_tests tests/launch_options_tests.cpp)
    target_link_libraries(strefa_launch_options_tests PRIVATE strefa_launch)
    strefa_add_cpu_test(app.launch_options strefa_launch_options_tests unit)
    add_executable(strefa_scene_benchmark_tests tests/scene_benchmark_tests.cpp)
    target_link_libraries(strefa_scene_benchmark_tests PRIVATE strefa_launch strefa_benchmark_report)
    strefa_add_cpu_test(app.scene_benchmark strefa_scene_benchmark_tests unit)
    add_executable(strefa_vfx_tests tests/vfx_tests.cpp)
    target_link_libraries(strefa_vfx_tests PRIVATE strefa_sim strefa_launch)
    strefa_add_cpu_test(game.vfx_contract strefa_vfx_tests unit)
    add_executable(strefa_fluid_tests tests/fluid_tests.cpp)
    target_link_libraries(strefa_fluid_tests PRIVATE strefa_launch)
    strefa_add_cpu_test(physics.fluid_reference strefa_fluid_tests physics)
    if(STREFA_EXPERIMENT_PBF_CPU)
        # Smoke run of the experiment: it exits 1 when the state checksum differs across thread counts.
        strefa_add_cpu_test(experiments.pbf_cpu_bench strefa_pbf_cpu_bench determinism PROCESSORS 2
            ARGS --n 250,1000 --threads 1,2 --seconds 0.05 --blocks 1 --out pbf-cpu-bench-smoke)
    endif()
    add_executable(strefa_gameplay_tests tests/gameplay_tests.cpp)
    target_link_libraries(strefa_gameplay_tests PRIVATE strefa_gameplay strefa_input)
    strefa_add_cpu_test(game.protocol strefa_gameplay_tests unit)
    add_executable(strefa_clock_tests tests/clock_tests.cpp)
    target_link_libraries(strefa_clock_tests PRIVATE strefa_input)
    strefa_add_cpu_test(game.clock strefa_clock_tests unit)
    add_executable(strefa_core_tests tests/core_tests.cpp)
    target_link_libraries(strefa_core_tests PRIVATE strefa_core strefa_storage)
    strefa_add_cpu_test(core.settings strefa_core_tests unit)
    # sim.materials uses the automatic worker count (up to 2 threads).
    add_executable(strefa_sim_tests tests/sim_tests.cpp)
    target_link_libraries(strefa_sim_tests PRIVATE strefa_sim)
    strefa_add_cpu_test(sim.materials strefa_sim_tests "physics;slow" PROCESSORS 2)
    add_executable(strefa_thermal_conformance_tests tests/thermal_conformance_tests.cpp)
    target_link_libraries(strefa_thermal_conformance_tests PRIVATE strefa_conformance)
    # One entry per scene (each builds a sim::World: up to 2 worker threads) plus a fast entry for the parser and
    # the thresholds file, which also checks that this list names every scene of src/app/thermal_conformance.cpp.
    # No scene takes over 10 s in Release (1-7 s on a desktop), so none is labelled `slow`.
    set(strefa_thermal_scenes rod chamber pulse open_beam door water_heater lava_water ice_heater gunpowder_line
        acid_stone)
    set(strefa_thermal_thresholds ${CMAKE_CURRENT_SOURCE_DIR}/tests/conformance/thermal_thresholds.txt)
    string(REPLACE ";" "," strefa_thermal_scene_list "${strefa_thermal_scenes}")
    strefa_add_cpu_test(physics.thermal_conformance_cpu.thresholds strefa_thermal_conformance_tests unit
        ARGS ${strefa_thermal_thresholds} ${CMAKE_CURRENT_BINARY_DIR}/thermal-conformance-cpu/thresholds
             --scenes ${strefa_thermal_scene_list})
    foreach(scene IN LISTS strefa_thermal_scenes)
        strefa_add_cpu_test(physics.thermal_conformance_cpu.${scene} strefa_thermal_conformance_tests physics
            PROCESSORS 2
            ARGS ${strefa_thermal_thresholds} ${CMAKE_CURRENT_BINARY_DIR}/thermal-conformance-cpu/${scene}
                 --scene ${scene})
    endforeach()
    add_executable(strefa_numerics_tests tests/numerics_tests.cpp)
    target_link_libraries(strefa_numerics_tests PRIVATE strefa_sim)
    strefa_add_cpu_test(sim.numerics_parallel strefa_numerics_tests determinism PROCESSORS 4)
    add_executable(strefa_golden_master_tests tests/golden_master_tests.cpp)
    target_link_libraries(strefa_golden_master_tests PRIVATE strefa_sim)
    # References per toolchain in tests/golden/; on a mismatch the actual values land next to the CTest logs.
    strefa_add_cpu_test(sim.golden_master strefa_golden_master_tests "golden;determinism;slow" PROCESSORS 4
        ARGS --golden-dir ${CMAKE_SOURCE_DIR}/tests/golden
             --actual ${CMAKE_BINARY_DIR}/Testing/Temporary/golden-actual.txt)
    add_executable(strefa_game_tests tests/game_tests.cpp)
    target_link_libraries(strefa_game_tests PRIVATE strefa_input)
    strefa_add_cpu_test(game.input_pose strefa_game_tests unit)
    add_executable(strefa_laboratory_tests tests/laboratory_tests.cpp)
    target_link_libraries(strefa_laboratory_tests PRIVATE strefa_sim)
    strefa_add_cpu_test(sim.laboratory_worker strefa_laboratory_tests unit)
    add_executable(strefa_thermal_tests tests/thermal_tests.cpp)
    target_link_libraries(strefa_thermal_tests PRIVATE strefa_options)
    target_include_directories(strefa_thermal_tests PRIVATE src)
    strefa_add_cpu_test(physics.thermal_contract strefa_thermal_tests physics)
    add_executable(strefa_cell_vector_tests tests/cell_vector_tests.cpp)
    target_link_libraries(strefa_cell_vector_tests PRIVATE strefa_options)
    target_include_directories(strefa_cell_vector_tests PRIVATE src)
    strefa_add_cpu_test(sim.cell_allocator strefa_cell_vector_tests unit)
    add_executable(strefa_ui_input_tests tests/ui_input_tests.cpp)
    target_link_libraries(strefa_ui_input_tests PRIVATE strefa_gameplay)
    strefa_add_cpu_test(ui.input_clamp strefa_ui_input_tests unit)
    if(STREFA_BUILD_APP)
        add_executable(strefa_gpu_platform_tests tests/gpu_platform_tests.cpp)
        target_link_libraries(strefa_gpu_platform_tests PRIVATE strefa_gpu strefa_platform OpenGL::GL)
        add_dependencies(strefa_gpu_platform_tests strefa_runtime_assets)
        add_test(NAME gpu.platform_dispatch COMMAND strefa_gpu_platform_tests
            $<TARGET_FILE_DIR:strefa_zero>/assets/shaders ${CMAKE_CURRENT_BINARY_DIR}/platform-dispatch-profile)
        set_tests_properties(gpu.platform_dispatch PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 60 SKIP_RETURN_CODE 77)
        add_test(NAME app.opengl_smoke COMMAND strefa_zero --smoke-test
            --profile ${CMAKE_CURRENT_BINARY_DIR}/smoke-profile)
        set_tests_properties(app.opengl_smoke PROPERTIES LABELS "integration;graphics" TIMEOUT 30)
        add_test(NAME app.laboratory_responsiveness COMMAND strefa_qa --lab-smoke-test
            --profile ${CMAKE_CURRENT_BINARY_DIR}/laboratory-smoke-profile)
        set_tests_properties(app.laboratory_responsiveness PROPERTIES LABELS "integration;graphics;performance" TIMEOUT 30)
        add_test(NAME app.laboratory_four_threads COMMAND strefa_qa --lab-smoke-test --physics-threads 4
            --profile ${CMAKE_CURRENT_BINARY_DIR}/laboratory-four-thread-profile)
        set_tests_properties(app.laboratory_four_threads PROPERTIES LABELS "integration;graphics;performance" TIMEOUT 30)
        add_test(NAME app.shared_session COMMAND strefa_qa --session-smoke-test
            --profile ${CMAKE_CURRENT_BINARY_DIR}/shared-session-profile)
        add_test(NAME gpu.shader_cache COMMAND strefa_qa --shader-cache-check
            --profile ${CMAKE_CURRENT_BINARY_DIR}/shader-cache-profile)
        set_tests_properties(app.shared_session gpu.shader_cache PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 90 SKIP_RETURN_CODE 77)
        add_executable(strefa_lighting_pressure_tests tests/lighting_pressure_tests.cpp)
        target_link_libraries(strefa_lighting_pressure_tests PRIVATE strefa_gpu strefa_platform OpenGL::GL)
        add_dependencies(strefa_lighting_pressure_tests strefa_runtime_assets)
        add_test(NAME gpu.lighting_pressure COMMAND strefa_lighting_pressure_tests $<TARGET_FILE_DIR:strefa_zero>/assets/shaders ${CMAKE_CURRENT_BINARY_DIR}/lighting-pressure-profile)
        set_tests_properties(gpu.lighting_pressure PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        add_executable(strefa_thermal_gpu_tests tests/thermal_gpu_tests.cpp)
        target_link_libraries(strefa_thermal_gpu_tests PRIVATE strefa_gpu strefa_platform OpenGL::GL)
        add_dependencies(strefa_thermal_gpu_tests strefa_runtime_assets)
        add_test(NAME gpu.thermal_edges COMMAND strefa_thermal_gpu_tests $<TARGET_FILE_DIR:strefa_zero>/assets/shaders ${CMAKE_CURRENT_BINARY_DIR}/thermal-edges-profile)
        set_tests_properties(gpu.thermal_edges PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.thermal_ui COMMAND strefa_qa --gpu-smoke-test --gpu-thermal on --gl-debug --profile ${CMAKE_CURRENT_BINARY_DIR}/thermal-ui-profile)
        set_tests_properties(gpu.thermal_ui PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 180 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.thermal COMMAND strefa_qa --gpu-thermal-check --gl-debug --profile ${CMAKE_CURRENT_BINARY_DIR}/thermal-profile)
        set_tests_properties(gpu.thermal PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 900 SKIP_RETURN_CODE 77)
        # --gpu-thermal-conformance has no gpu.* test yet: today it compares nothing, and a green GPU test would
        # pretend conformance (a skip would fail the nightly --fail-on-skipped). It comes with the GPU side (#48);
        # the CPU side is physics.thermal_conformance_cpu.*.
        add_test(NAME gpu.vfx COMMAND strefa_qa --gpu-vfx-check --gl-debug --profile ${CMAKE_CURRENT_BINARY_DIR}/vfx-profile)
        set_tests_properties(gpu.vfx PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.lighting COMMAND strefa_qa --gpu-lighting-check --gl-debug --profile ${CMAKE_CURRENT_BINARY_DIR}/lighting-profile)
        set_tests_properties(gpu.lighting PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.renderer COMMAND strefa_qa --gpu-render-check --gl-debug --profile ${CMAKE_CURRENT_BINARY_DIR}/render-profile)
        set_tests_properties(gpu.renderer PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 180 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.fluid_quality COMMAND strefa_qa --gpu-fluid-check --gpu-fluid-profile balanced --profile ${CMAKE_CURRENT_BINARY_DIR}/fluid-quality-profile)
        set_tests_properties(gpu.fluid_quality PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.gameplay COMMAND strefa_qa --gameplay-check --profile ${CMAKE_CURRENT_BINARY_DIR}/gameplay-profile)
        set_tests_properties(gpu.gameplay PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 180 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.mission COMMAND strefa_qa --mission-test --profile ${CMAKE_CURRENT_BINARY_DIR}/mission-profile)
        foreach(pbf_size 64 128)
            foreach(pbf_case liquid mission coupling)
                if(pbf_case STREQUAL "liquid")
                    set(pbf_flag --gpu-liquid-test)
                elseif(pbf_case STREQUAL "mission")
                    set(pbf_flag --mission-test)
                else()
                    set(pbf_flag --gpu-coupling-check)
                endif()
                set(pbf_test "gpu.pbf_${pbf_size}_${pbf_case}")
                add_test(NAME ${pbf_test} COMMAND strefa_qa ${pbf_flag} --gpu-pbf-size ${pbf_size}
                    --profile ${CMAKE_CURRENT_BINARY_DIR}/${pbf_test}-profile)
                set_tests_properties(${pbf_test} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
            endforeach()
        endforeach()
        foreach(restrict_case bindings liquid mission coupling)
            if(restrict_case STREQUAL "bindings")
                set(restrict_flag --gpu-pbf-restrict-check)
            elseif(restrict_case STREQUAL "liquid")
                set(restrict_flag --gpu-liquid-test)
            elseif(restrict_case STREQUAL "mission")
                set(restrict_flag --mission-test)
            else()
                set(restrict_flag --gpu-coupling-check)
            endif()
            add_test(NAME gpu.pbf_restrict_${restrict_case} COMMAND strefa_qa ${restrict_flag} --gpu-pbf-restrict on
                --profile ${CMAKE_CURRENT_BINARY_DIR}/pbf-restrict-${restrict_case}-profile)
            set_tests_properties(gpu.pbf_restrict_${restrict_case} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        endforeach()
        foreach(restrict_layout aos soa)
            foreach(restrict_index sorted reused)
                set(restrict_hot "gpu.pbf_restrict_hot_${restrict_layout}_${restrict_index}")
                add_test(NAME ${restrict_hot} COMMAND strefa_qa --gpu-hot-check --gpu-pbf-restrict on
                    --gpu-layout ${restrict_layout} --gpu-neighbors ${restrict_index} --profile ${CMAKE_CURRENT_BINARY_DIR}/${restrict_hot}-profile)
                set_tests_properties(${restrict_hot} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
            endforeach()
        endforeach()
        add_test(NAME gpu.instrumentation COMMAND strefa_qa --gpu-profile-check --profile ${CMAKE_CURRENT_BINARY_DIR}/instrumentation-profile)
        foreach(hot_layout aos soa)
            foreach(hot_index sorted reused)
                set(hot_test "gpu.hot_${hot_layout}_${hot_index}")
                add_test(NAME ${hot_test} COMMAND strefa_qa --gpu-hot-check --gpu-layout ${hot_layout} --gpu-neighbors ${hot_index} --profile ${CMAKE_CURRENT_BINARY_DIR}/${hot_test}-profile)
                set_tests_properties(${hot_test} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
            endforeach()
        endforeach()
        foreach(hot_mode narrow sorted)
            add_test(NAME gpu.hot_mission_${hot_mode} COMMAND strefa_qa --mission-test --gpu-neighbor-reads ${hot_mode} --profile ${CMAKE_CURRENT_BINARY_DIR}/hot-mission-${hot_mode}-profile)
            set_tests_properties(gpu.hot_mission_${hot_mode} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        endforeach()
        add_test(NAME gpu.hot_immutable COMMAND strefa_qa --gpu-hot-check --gpu-storage auto --profile ${CMAKE_CURRENT_BINARY_DIR}/hot-immutable-profile)
        set_tests_properties(gpu.hot_immutable PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        foreach(cost_layout aos soa)
            add_test(NAME gpu.cost_${cost_layout} COMMAND strefa_qa --gpu-cost-check --gpu-layout ${cost_layout} --profile ${CMAKE_CURRENT_BINARY_DIR}/cost-${cost_layout}-profile)
            set_tests_properties(gpu.cost_${cost_layout} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        endforeach()
        add_test(NAME gpu.cost_immutable COMMAND strefa_qa --gpu-cost-check --gpu-storage auto --profile ${CMAKE_CURRENT_BINARY_DIR}/cost-immutable-profile)
        set_tests_properties(gpu.cost_immutable PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.transport COMMAND strefa_qa --gpu-transport-check --profile ${CMAKE_CURRENT_BINARY_DIR}/transport-profile)
        set_tests_properties(gpu.transport PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.transport_mission COMMAND strefa_qa --mission-test --gpu-storage auto --profile ${CMAKE_CURRENT_BINARY_DIR}/transport-mission-profile)
        set_tests_properties(gpu.transport_mission PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.work_gating COMMAND strefa_qa --gpu-work-check --profile ${CMAKE_CURRENT_BINARY_DIR}/work-profile)
        set_tests_properties(gpu.work_gating PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.work_mission COMMAND strefa_qa --mission-test --gpu-phase-gating on --gpu-zero-projection on
            --profile ${CMAKE_CURRENT_BINARY_DIR}/work-mission-profile)
        set_tests_properties(gpu.work_mission PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        foreach(work_layout aos soa)
            foreach(work_neighbors sorted reused)
                if(work_layout STREQUAL "soa" AND work_neighbors STREQUAL "reused")
                    continue()
                endif()
                set(work_test "gpu.work_gating_${work_layout}_${work_neighbors}")
                add_test(NAME ${work_test} COMMAND strefa_qa --gpu-work-check --gpu-layout ${work_layout}
                    --gpu-neighbors ${work_neighbors} --profile ${CMAKE_CURRENT_BINARY_DIR}/${work_test}-profile)
                set_tests_properties(${work_test} PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
            endforeach()
        endforeach()
        add_test(NAME gpu.coupling COMMAND strefa_qa --gpu-coupling-check --profile ${CMAKE_CURRENT_BINARY_DIR}/coupling-profile)
        set_tests_properties(gpu.coupling PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.neighbors COMMAND strefa_qa --gpu-neighbor-check --profile ${CMAKE_CURRENT_BINARY_DIR}/neighbor-profile)
        set_tests_properties(gpu.neighbors PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.execution COMMAND strefa_qa --gpu-execution-check --profile ${CMAKE_CURRENT_BINARY_DIR}/execution-profile)
        set_tests_properties(gpu.execution PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        add_test(NAME gpu.readback_ring COMMAND strefa_qa --gpu-readback-check --profile ${CMAKE_CURRENT_BINARY_DIR}/readback-profile)
        set_tests_properties(gpu.readback_ring PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 60 SKIP_RETURN_CODE 77)
        set_tests_properties(gpu.instrumentation PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 60 SKIP_RETURN_CODE 77)
        set_tests_properties(gpu.mission PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        # Window test limits: >= 2x the slowest llvmpipe run (mission_ui 54.2 s incl. its own 55 s deadline,
        # mission_ui_quick 45.4 s, laboratory_ui 73.7 s); each writes progress.txt once per second.
        add_test(NAME gpu.mission_ui COMMAND strefa_zero --mission-smoke-test --profile ${CMAKE_CURRENT_BINARY_DIR}/mission-ui-profile)
        set_tests_properties(gpu.mission_ui PROPERTIES LABELS "integration;graphics;gpu;performance" TIMEOUT 120 SKIP_RETURN_CODE 77)
        # Informational on software renderers: passes on complete output, never on timing thresholds.
        # gpu.scene_benchmark_content then checks the CSV: visible window, frames, GPU samples, status ok.
        # A skipped or filtered-out run must not leave a stale CSV for the content check.
        add_test(NAME gpu.scene_benchmark_clean COMMAND ${CMAKE_COMMAND} -E rm -rf
            ${CMAKE_CURRENT_BINARY_DIR}/scene-benchmark-profile)
        set_tests_properties(gpu.scene_benchmark_clean PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 30
            FIXTURES_SETUP scene_benchmark_clean)
        add_test(NAME gpu.scene_benchmark COMMAND strefa_qa --scene-benchmark gpu:dam-break,lab:wood-fire --seconds 2
            --vsync off --profile ${CMAKE_CURRENT_BINARY_DIR}/scene-benchmark-profile)
        set_tests_properties(gpu.scene_benchmark PROPERTIES LABELS "integration;graphics;gpu;performance" TIMEOUT 120
            SKIP_RETURN_CODE 77 FIXTURES_SETUP scene_benchmark_output FIXTURES_REQUIRED scene_benchmark_clean)
        add_test(NAME gpu.scene_benchmark_content COMMAND ${CMAKE_COMMAND}
            -DPROFILE=${CMAKE_CURRENT_BINARY_DIR}/scene-benchmark-profile -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_benchmark_check.cmake)
        set_tests_properties(gpu.scene_benchmark_content PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 30
            FIXTURES_REQUIRED scene_benchmark_output SKIP_REGULAR_EXPRESSION "STREFA_SKIPPED")
        # A fresh profile and empty driver shader caches (NVIDIA on Windows honours only a new cache path, Mesa the
        # switch): the first start compiles every program, so gpu.shader_progress_frames can require frames of the
        # "Kompilacja shaderów" screen.
        add_test(NAME gpu.mission_ui_quick_clean COMMAND ${CMAKE_COMMAND} -E rm -rf
            ${CMAKE_CURRENT_BINARY_DIR}/mission-ui-quick-profile ${CMAKE_CURRENT_BINARY_DIR}/mission-ui-quick-driver-cache)
        set_tests_properties(gpu.mission_ui_quick_clean PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 30
            FIXTURES_SETUP mission_ui_quick_clean)
        add_test(NAME gpu.mission_ui_quick COMMAND strefa_qa --mission-ui-smoke-test --profile ${CMAKE_CURRENT_BINARY_DIR}/mission-ui-quick-profile)
        set_tests_properties(gpu.mission_ui_quick PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77
            FIXTURES_REQUIRED mission_ui_quick_clean FIXTURES_SETUP mission_ui_quick_output
            ENVIRONMENT "MESA_SHADER_CACHE_DISABLE=true;__GL_SHADER_DISK_CACHE_PATH=${CMAKE_CURRENT_BINARY_DIR}/mission-ui-quick-driver-cache")
        add_test(NAME gpu.shader_progress_frames COMMAND ${CMAKE_COMMAND}
            -DPROFILE=${CMAKE_CURRENT_BINARY_DIR}/mission-ui-quick-profile -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/shader_progress_check.cmake)
        set_tests_properties(gpu.shader_progress_frames PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 30
            FIXTURES_REQUIRED mission_ui_quick_output SKIP_REGULAR_EXPRESSION "STREFA_SKIPPED")
        add_test(NAME app.mode_faults COMMAND strefa_qa --mode-fault-test --profile ${CMAKE_CURRENT_BINARY_DIR}/mode-faults-profile)
        set_tests_properties(app.mode_faults PROPERTIES LABELS "integration;graphics" TIMEOUT 60)
        add_test(NAME gpu.granular_physics COMMAND strefa_qa --gpu-test --profile ${CMAKE_CURRENT_BINARY_DIR}/gpu-test-profile)
        add_test(NAME gpu.liquid_physics COMMAND strefa_qa --gpu-liquid-test --profile ${CMAKE_CURRENT_BINARY_DIR}/gpu-liquid-profile)
        add_test(NAME gpu.flow_behaviour COMMAND strefa_qa --gpu-flow-test --profile ${CMAKE_CURRENT_BINARY_DIR}/gpu-flow-profile)
        set_tests_properties(gpu.flow_behaviour PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600 SKIP_RETURN_CODE 77)
        set_tests_properties(gpu.liquid_physics PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 240 SKIP_RETURN_CODE 77)
        set_tests_properties(gpu.granular_physics PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 180 SKIP_RETURN_CODE 77)
        # Brush counts after fixtures and scene resets must equal a fresh world's (history-dependent spawn bug).
        add_test(NAME gpu.brush_history COMMAND strefa_qa --gpu-brush-check --profile ${CMAKE_CURRENT_BINARY_DIR}/brush-history-profile)
        add_test(NAME gpu.brush_history_sorted_aos COMMAND strefa_qa --gpu-brush-check --gpu-neighbors sorted --gpu-layout aos
            --profile ${CMAKE_CURRENT_BINARY_DIR}/brush-history-sorted-aos-profile)
        set_tests_properties(gpu.brush_history gpu.brush_history_sorted_aos PROPERTIES LABELS "integration;graphics;gpu"
            TIMEOUT 120 SKIP_RETURN_CODE 77)
        # N06: batched explosions without a mission, and the mission with the batched_blasts flag.
        add_test(NAME gpu.lab_blast COMMAND strefa_qa --gpu-check lab-blast --profile ${CMAKE_CURRENT_BINARY_DIR}/lab-blast-profile)
        add_test(NAME gpu.lab_blast_mission COMMAND strefa_qa --gpu-check lab-blast --gpu-batched-blasts on
            --profile ${CMAKE_CURRENT_BINARY_DIR}/lab-blast-mission-profile)
        set_tests_properties(gpu.lab_blast gpu.lab_blast_mission PROPERTIES LABELS "integration;graphics;gpu"
            TIMEOUT 120 SKIP_RETURN_CODE 77)
        # Z05: single-group body reduction against the two-dispatch summation order, bit for bit.
        add_test(NAME gpu.coupling_bitwise COMMAND strefa_qa --gpu-check coupling-bitwise
            --profile ${CMAKE_CURRENT_BINARY_DIR}/coupling-bitwise-profile)
        set_tests_properties(gpu.coupling_bitwise PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 300
            SKIP_RETURN_CODE 77)
        # Thermal digests for bit-exact optimizations; the test checks that the series repeats within one run.
        add_test(NAME gpu.thermal_bits COMMAND strefa_qa --gpu-check thermal-bits
            --profile ${CMAKE_CURRENT_BINARY_DIR}/thermal-bits-profile)
        set_tests_properties(gpu.thermal_bits PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 300
            SKIP_RETURN_CODE 77 ENVIRONMENT "STREFA_THERMAL_BITS_TICKS=120")
        # GAME-3: shotgun recoil and pellets, C4 sticking and remote detonation in the mission.
        add_test(NAME gpu.weapons COMMAND strefa_qa --gpu-check weapons --profile ${CMAKE_CURRENT_BINARY_DIR}/weapons-profile)
        set_tests_properties(gpu.weapons PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        # Sparring arena: ArenaState layout, reset, one visible rival, no targets or exit.
        add_test(NAME gpu.arena COMMAND strefa_qa --gpu-check arena --profile ${CMAKE_CURRENT_BINARY_DIR}/arena-profile)
        set_tests_properties(gpu.arena PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 120 SKIP_RETURN_CODE 77)
        # Fire v2 (#112): charcoal kiln, sealed against vented.
        add_test(NAME gpu.thermal_kiln COMMAND strefa_qa --gpu-check thermal-kiln
            --profile ${CMAKE_CURRENT_BINARY_DIR}/thermal-kiln-profile)
        set_tests_properties(gpu.thermal_kiln PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 300
            SKIP_RETURN_CODE 77)
        # Gas-stage gate ABBA; CTest runs the quick plan (same code paths, any renderer), the measurement the full plan
        # through scripts/profiling/profile-thermal-gate.ps1.
        add_test(NAME gpu.thermal_gate COMMAND strefa_qa --gpu-check thermal-gate
            --profile ${CMAKE_CURRENT_BINARY_DIR}/thermal-gate-profile)
        set_tests_properties(gpu.thermal_gate PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 300
            SKIP_RETURN_CODE 77 ENVIRONMENT "STREFA_THERMAL_GATE_PLAN=quick")
        # Z08: quality gates and cost per PBF/contact iteration count. CTest runs the quick plan (8/12 and 4/6, liquids
        # and grains, short timing); the measurement runs the full plan (see docs/maintenance/GPU_CHECK.md).
        add_test(NAME gpu.iteration_sweep COMMAND strefa_qa --gpu-check iteration-sweep
            --profile ${CMAKE_CURRENT_BINARY_DIR}/iteration-sweep-profile)
        set_tests_properties(gpu.iteration_sweep PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 600
            SKIP_RETURN_CODE 77 ENVIRONMENT "STREFA_ITERATION_SWEEP_PLAN=quick")
        # Z01: cost model of a GPU tick. CTest runs the quick plan (same code paths, small sizes, any renderer); the
        # measurement runs the full plan through scripts/profiling/profile-cost-model.ps1. Not in ci-smoke.
        add_test(NAME gpu.cost_model COMMAND strefa_qa --gpu-check cost-model --profile ${CMAKE_CURRENT_BINARY_DIR}/cost-model-profile)
        set_tests_properties(gpu.cost_model PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 300 SKIP_RETURN_CODE 77
            ENVIRONMENT "STREFA_COST_MODEL_PLAN=quick")
        add_test(NAME gpu.laboratory_ui COMMAND strefa_qa --gpu-smoke-test --profile ${CMAKE_CURRENT_BINARY_DIR}/gpu-ui-profile)
        set_tests_properties(gpu.laboratory_ui PROPERTIES LABELS "integration;graphics;gpu" TIMEOUT 150 SKIP_RETURN_CODE 77)
        add_test(NAME app.opengl33_smoke COMMAND strefa_zero --smoke-test --opengl33 --profile ${CMAKE_CURRENT_BINARY_DIR}/legacy-smoke-profile)
        set_tests_properties(app.opengl33_smoke PROPERTIES LABELS "integration;graphics" TIMEOUT 30)

        # Window/GPU tests run in CI on Mesa llvmpipe (`ctest -L '^ci-smoke$'`, also build.sh --test-suite smoke);
        # `ci-gl33` is the subset repeated under MESA_GL_VERSION_OVERRIDE=3.3.
        foreach(smoke_test app.opengl_smoke app.opengl33_smoke app.mode_faults gpu.platform_dispatch gpu.gameplay
            gpu.mission_ui_quick gpu.shader_cache gpu.lighting_pressure gpu.readback_ring gpu.instrumentation
            gpu.renderer app.laboratory_responsiveness app.laboratory_four_threads gpu.scene_benchmark_clean
            gpu.scene_benchmark gpu.scene_benchmark_content gpu.brush_history gpu.lab_blast gpu.lab_blast_mission
            gpu.mission_ui_quick_clean gpu.shader_progress_frames)
            set_property(TEST ${smoke_test} APPEND PROPERTY LABELS ci-smoke)
        endforeach()
        set_property(TEST app.opengl33_smoke app.mode_faults APPEND PROPERTY LABELS ci-gl33)
        # Verdict includes a wall-clock threshold (UI frame p95 <= 100 ms, mission deadline): junit-summary.py lists
        # these failures apart from functional ones, since a software renderer misses them by design.
        set_property(TEST app.laboratory_responsiveness app.laboratory_four_threads gpu.laboratory_ui gpu.thermal_ui
            gpu.mission_ui APPEND PROPERTY LABELS perf-wallclock)
    endif()

    # One GL context at a time: graphics tests stay serial under `ctest -j`. Every test must declare
    # labels and a timeout (the ctest default of 1500 s would hide a hang).
    get_property(strefa_tests DIRECTORY PROPERTY TESTS)
    foreach(strefa_test IN LISTS strefa_tests)
        get_test_property(${strefa_test} LABELS test_labels)
        get_test_property(${strefa_test} TIMEOUT test_timeout)
        if(NOT test_labels OR NOT test_timeout)
            message(FATAL_ERROR "Test ${strefa_test} nie ma etykiet (LABELS) lub limitu czasu (TIMEOUT).")
        endif()
        if("graphics" IN_LIST test_labels)
            math(EXPR test_timeout "${test_timeout} * ${STREFA_GPU_TIMEOUT_SCALE}")
            set_tests_properties(${strefa_test} PROPERTIES RESOURCE_LOCK gpu TIMEOUT ${test_timeout})
            set_property(TEST ${strefa_test} APPEND PROPERTY ENVIRONMENT
                STREFA_GPU_TIMEOUT_SCALE=${STREFA_GPU_TIMEOUT_SCALE})
        endif()
    endforeach()
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT STREFA_IPO_SUPPORTED OUTPUT STREFA_IPO_MESSAGE)
if(STREFA_IPO AND STREFA_IPO_SUPPORTED)
    foreach(own_target strefa_sim strefa_input strefa_launch strefa_physics strefa_core strefa_storage
        strefa_platform strefa_gpu strefa_ui strefa_app strefa_diagnostics strefa_zero strefa_qa strefa_core_tests strefa_sim_tests strefa_game_tests strefa_laboratory_tests strefa_numerics_tests strefa_clock_tests)
        if(TARGET ${own_target})
            set_property(TARGET ${own_target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
        endif()
    endforeach()
endif()


