// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "animation/Animation_Graph.hpp"

#include <glm/vec2.hpp>

/// Where the boxes and arrows of a graph go, without drawing anything. The graph is in texts; the screen
/// in pixels, and `unit` is the pixels of a text.
namespace engine
{

    struct Graph_View
    {
        glm::vec2 center { 0.f };                       // the point of the graph in the middle of the canvas
        float     zoom = 1.f;

        static constexpr float smallest = 0.4f, largest = 1.6f;

        glm::vec2 to_screen (const glm::vec2 & point, const glm::vec2 & middle, float unit) const { return middle + (point - center) * zoom * unit; }
        glm::vec2 to_graph  (const glm::vec2 & point, const glm::vec2 & middle, float unit) const { return center + (point - middle) / (zoom * unit); }

        /// `factor` times nearer: the point of the graph under `mouse` does not move.
        void zoom_at (const glm::vec2 & mouse, float factor, const glm::vec2 & middle, float unit);
    };

    struct Arrow { glm::vec2 from, to, head; };

    /// From the border of a box to the border of another; `half` is half their size. With an arrow the
    /// other way round, each one moves half of `apart` to its own side.
    Arrow make_arrow (const glm::vec2 & from_box, const glm::vec2 & to_box, const glm::vec2 & half, bool has_opposite, float apart);

    float distance_to_arrow (const Arrow & arrow, const glm::vec2 & point);

    /// Places the states in columns by the steps that there are from the first one.
    void  arrange (Animation_Graph::Layer & layer);

}
