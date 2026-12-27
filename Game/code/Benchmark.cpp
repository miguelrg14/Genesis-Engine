// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Benchmark.hpp"

#include <cmath>

using namespace engine;

namespace
{

    constexpr std::size_t stages[]        = { 0, 1'000, 10'000, 50'000 };

    /// Of the benchmark of the animations: how many foxes, and whether the far ones skip poses.
    struct Crowd { std::size_t count; bool skips; };

    constexpr Crowd crowds[] = { { 0, true }, { 1, false }, { 1, true }, { 100, false }, { 100, true }, { 500, false }, { 500, true } };

    constexpr int         warm_up_frames  = 60;            // the task timings are moving averages
    constexpr int         measured_frames = 120;

}

Benchmark::Benchmark (Application & given_application, bool animation)
:
    Task       ("Benchmark", Priority::scripts + 1),      // after the scene has made its meshes
    application(given_application),
    foxes      (animation)
{
}

void Benchmark::initialize ()
{
    mesh     = application.get_resources ().mesh ("cube");
    material = std::make_shared< Material >();

    material->shader = application.get_resources ().shader ("lit");
    material->color  = { 0.5f, 0.7f, 0.9f };

    application.get_window   ().set_vsync   (false);
    application.get_debug_ui ().set_visible (false);

    file.open (foxes ? "benchmark_animation.csv" : "benchmark.csv");
    file << (foxes ? "foxes,skipping" : "cubes") << ",frame_ms,draw_calls,culled,system,system_ms\n";
}

void Benchmark::execute (float delta_time)
{
    if (++frame <= warm_up_frames) return;

    total += double(delta_time);

    for (const Kernel::Task_Timing & timing : application.get_kernel ().get_task_timings ())
    {
        task_totals[timing.task->get_name ()] += double(timing.milliseconds);
    }

    if (frame < warm_up_frames + measured_frames) return;

    report ();

    if (++stage == (foxes ? std::size (crowds) : std::size (stages))) { --stage; application.quit (); return; }

    if (foxes)
    {
        application.get_animation_system ().set_skipping (crowds[stage].skips);
        add_foxes (crowds[stage].count);
    }
    else grow_to (stages[stage]);

    task_totals.clear ();
    total = 0.0;
    frame = 0;
}

void Benchmark::grow_to (std::size_t count)
{
    Registry & registry = application.get_registry ();

    for (; cubes < count; ++cubes)
    {
        // Rows of 100 that move away from the camera, stacked in layers of 100 x 100.
        const auto column = float(cubes % 100), row = float(cubes / 100 % 100), layer = float(cubes / 10'000);

        const Entity cube = registry.create ();

        Transform & transform = registry.add< Transform >(cube);
        transform.position = { (column - 49.5f) * 0.8f, 0.6f + layer * 0.8f, -16.f - row * 0.8f };
        transform.scale    = glm::vec3(0.5f);

        registry.add< Mesh_Renderer >(cube, mesh, material);
        registry.add< Velocity      >(cube, glm::vec3(0.f), glm::vec3(1.f, 0.5f, 0.2f));
    }
}

void Benchmark::add_foxes (std::size_t count)
{
    Registry         & registry  = application.get_registry ();
    Resource_Manager & resources = application.get_resources ();

    const auto model = resources.model     ("models/Fox.glb");
    const auto graph = resources.animation ("animations/fox.json");

    for (; cubes < count; ++cubes)
    {
        // Rows of 20 that move away from the camera: some near, most of them far.
        const auto column = float(cubes % 20), row = float(cubes / 20);

        const Entity fox = registry.create ();

        Transform & transform = registry.add< Transform >(fox);
        transform.position = { (column - 9.5f) * 1.2f, 0.f, 1.f - row * 1.5f };
        transform.scale    = glm::vec3(0.011f);

        registry.add< Mesh_Renderer >(fox, model->mesh, resources.material ("fox"));

        Animator & animator = registry.add< Animator >(fox);
        animator.model = model;
        animator.graph = graph;
        animator.player.set (*graph, "speed", 4.f);              // between walking and running
    }
}

void Benchmark::report ()
{
    const Renderer & renderer = application.get_renderer ();

    const double frame_ms = total / measured_frames * 1000.0;

    const std::string label = foxes ? std::to_string (cubes) + ',' + (crowds[stage].skips ? "on" : "off") : std::to_string (cubes);

    log_info ("Benchmark: %s: %.2f ms per frame, %u draw calls, %u culled",
              label.c_str (), frame_ms, renderer.get_draw_calls (), renderer.get_culled ());

    for (const auto & [system, milliseconds] : task_totals)
    {
        file << label << ',' << frame_ms << ',' << renderer.get_draw_calls () << ',' << renderer.get_culled () << ','
             << system << ',' << milliseconds / measured_frames << '\n';
    }

    file.flush ();
}
