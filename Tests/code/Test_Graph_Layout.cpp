// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The canvas of the animation window, without its drawing.

#include "Test_Framework.hpp"

#include <editor/Graph_Layout.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>

using namespace engine;

namespace
{

    constexpr glm::vec2 half { 5.5f, 1.8f };

}

TEST (opposite_arrows_do_not_overlap)
{
    const glm::vec2 a { 0.f, 0.f }, b { 16.f, 0.f };

    const Arrow there = make_arrow (a, b, half, true, 0.6f);
    const Arrow back  = make_arrow (b, a, half, true, 0.6f);

    CHECK (std::abs (std::abs (there.head.y - back.head.y) - 0.6f) < 1e-4f);

    // They go from border to border.
    CHECK (std::abs (there.from.x - 5.5f) < 1e-4f);
    CHECK (std::abs (there.to.x - 10.5f) < 1e-4f);
}

TEST (a_click_finds_the_nearest_arrow)
{
    const glm::vec2 a { 0.f, 0.f }, b { 16.f, 0.f };

    const Arrow there = make_arrow (a, b, half, true, 0.6f);
    const Arrow back  = make_arrow (b, a, half, true, 0.6f);
    const glm::vec2 near_there = there.head + glm::vec2(0.f, (there.head.y - back.head.y) * 0.2f);

    CHECK (distance_to_arrow (there, near_there) < distance_to_arrow (back, near_there));
    CHECK (distance_to_arrow (there, { 30.f, 0.f }) > 15.f);        // not on the line that goes on
}

TEST (arrange_leaves_no_box_over_another)
{
    Animation_Graph::Layer layer;

    for (const char * name : { "a", "b", "c", "d", "e" }) layer.states.push_back ({ .name = name });

    layer.first       = "a";
    layer.transitions = { { .from = "a", .to = "b" }, { .from = "a", .to = "c" }, { .from = "b", .to = "a" } };

    arrange (layer);

    for (std::size_t i = 0; i < layer.states.size (); ++i)
    {
        for (std::size_t j = i + 1; j < layer.states.size (); ++j)
        {
            const glm::vec2 apart = glm::abs (layer.states[i].place - layer.states[j].place);

            CHECK (apart.x > half.x * 2.f || apart.y > half.y * 2.f);
        }
    }

    CHECK (layer.states[0].place.x == 0.f);
    CHECK (layer.states[1].place.x == layer.states[2].place.x);
    CHECK (layer.states[3].place.x >  layer.states[1].place.x);       // no arrow reaches it
}

TEST (zoom_keeps_the_point_under_the_mouse)
{
    Graph_View view;
    view.center = { 3.f, -2.f };

    const glm::vec2 middle { 400.f, 300.f }, mouse { 520.f, 210.f };

    const glm::vec2 before = view.to_graph (mouse, middle, 16.f);

    view.zoom_at (mouse, 1.3f, middle, 16.f);

    CHECK (glm::distance (view.to_graph (mouse, middle, 16.f), before) < 1e-4f);
    CHECK (view.zoom > 1.f);

    view.zoom_at (mouse, 100.f, middle, 16.f);
    CHECK (view.zoom == Graph_View::largest);
}
