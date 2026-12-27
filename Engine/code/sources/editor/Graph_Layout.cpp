// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Graph_Layout.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace engine
{

    namespace
    {

        constexpr float column_step = 16.f, row_step = 6.f;

        /// How far from the middle of a box its border is, going that way.
        float to_border (const glm::vec2 & direction, const glm::vec2 & half)
        {
            const float x = std::abs (direction.x) > 1e-5f ? half.x / std::abs (direction.x) : 1e9f;
            const float y = std::abs (direction.y) > 1e-5f ? half.y / std::abs (direction.y) : 1e9f;

            return std::min (x, y);
        }

    }

    void Graph_View::zoom_at (const glm::vec2 & mouse, float factor, const glm::vec2 & middle, float unit)
    {
        const glm::vec2 point = to_graph (mouse, middle, unit);

        zoom   = std::clamp (zoom * factor, smallest, largest);
        center = point - (mouse - middle) / (zoom * unit);
    }

    Arrow make_arrow (const glm::vec2 & from_box, const glm::vec2 & to_box, const glm::vec2 & half, bool has_opposite, float apart)
    {
        const glm::vec2 way       = to_box - from_box;
        const float     length    = glm::length (way);
        const glm::vec2 direction = length > 1e-5f ? way / length : glm::vec2(1.f, 0.f);

        // Its left side: the one that comes back has it on the other one.
        const glm::vec2 side = has_opposite ? glm::vec2(direction.y, -direction.x) * apart * 0.5f : glm::vec2(0.f);

        const float cut = std::min (to_border (direction, half), length * 0.5f);

        Arrow arrow;

        arrow.from = from_box + direction * cut + side;
        arrow.to   = to_box   - direction * cut + side;
        arrow.head = (arrow.from + arrow.to) * 0.5f;

        return arrow;
    }

    float distance_to_arrow (const Arrow & arrow, const glm::vec2 & point)
    {
        const glm::vec2 way    = arrow.to - arrow.from;
        const float     square = glm::dot (way, way);
        const float     along  = square > 1e-10f ? std::clamp (glm::dot (point - arrow.from, way) / square, 0.f, 1.f) : 0.f;

        return glm::distance (point, arrow.from + way * along);
    }

    void arrange (Animation_Graph::Layer & layer)
    {
        const std::size_t count = layer.states.size ();

        if (count == 0) return;

        const auto index_of = [&] (const std::string & name)
        {
            for (std::size_t i = 0; i < count; ++i) if (layer.states[i].name == name) return int(i);
            return -1;
        };

        std::vector< int >         column (count, -1);
        std::vector< std::size_t > queue;

        const int first = std::max (index_of (layer.first), 0);

        column[first] = 0;
        queue.push_back (first);

        for (std::size_t next = 0; next < queue.size (); ++next)
        {
            const std::string & name = layer.states[queue[next]].name;

            for (const Animation_Graph::Transition & transition : layer.transitions)
            {
                if (transition.from != name && !transition.from.empty ()) continue;

                const int to = index_of (transition.to);

                if (to < 0 || column[to] >= 0) continue;

                column[to] = column[queue[next]] + 1;
                queue.push_back (to);
            }
        }

        // The ones that no arrow reaches go after the rest.
        const int last = *std::ranges::max_element (column);

        for (int & each : column) if (each < 0) each = last + 1;

        std::vector< int > rows (std::size_t(last) + 2, 0);

        for (std::size_t i = 0; i < count; ++i)
        {
            const int row = rows[column[i]]++;

            layer.states[i].place = { float(column[i]) * column_step, float(row) * row_step };
        }
    }

}
