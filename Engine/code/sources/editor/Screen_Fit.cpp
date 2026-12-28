// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Screen_Fit.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <vector>

namespace engine
{

    namespace
    {

        /// "Pos=10,20" in a line, after a space or at its start. "ViewportPos=" is not one of them.
        std::optional< glm::vec2 > read_pair (const std::string & line, const std::string & name)
        {
            std::size_t place = line.find (name);

            while (place != std::string::npos && place != 0 && line[place - 1] != ' ') place = line.find (name, place + 1);

            if (place == std::string::npos) return std::nullopt;

            char *      comma = nullptr;
            const float x     = std::strtof (line.c_str () + place + name.size (), &comma);

            if (*comma != ',') return std::nullopt;

            return glm::vec2(x, std::strtof (comma + 1, nullptr));
        }

        void write_pair (std::string & line, const std::string & name, const glm::vec2 & value)
        {
            std::size_t place = line.find (name);

            while (place != std::string::npos && place != 0 && line[place - 1] != ' ') place = line.find (name, place + 1);

            if (place == std::string::npos) return;

            const std::size_t from = place + name.size ();
            std::size_t       to   = line.find_first_of (" \r", from);

            if (to == std::string::npos) to = line.size ();

            char text[32];
            std::snprintf (text, sizeof(text), "%d,%d", int(value.x), int(value.y));

            line.replace (from, to - from, text);
        }

        std::uint32_t read_id (const std::string & line, const std::string & name)
        {
            const std::size_t place = line.find (name);

            return place == std::string::npos ? 0 : std::uint32_t(std::strtoul (line.c_str () + place + name.size (), nullptr, 16));
        }

        /// A floating place for windows, with what was done to it.
        struct Moved { glm::vec2 offset, size; bool is_reduced; };

    }

    Ui_Rect fit_in_screens (const Ui_Rect & window, std::span< const Ui_Rect > work_areas, float title)
    {
        if (work_areas.empty ()) return window;

        const Ui_Rect * most    = &work_areas.front ();
        float           covered = 0.f;

        for (const Ui_Rect & area : work_areas)
        {
            const glm::vec2 shared = glm::max (glm::min (window.end (), area.end ()) - glm::max (window.position, area.position), glm::vec2(0.f));

            // The title can be taken: it is all inside from top to bottom, and enough of it from side to side.
            if (shared.x >= std::min (window.size.x, title * 4.f) && window.position.y - title >= area.position.y && window.position.y <= area.end ().y) return window;

            if (shared.x * shared.y > covered) { covered = shared.x * shared.y; most = &area; }
        }

        const glm::vec2 corner { most->position.x, most->position.y + title };

        Ui_Rect fitted;

        fitted.size     = glm::min (window.size, most->end () - corner);
        fitted.position = glm::clamp (window.position, corner, most->end () - fitted.size);

        return fitted;
    }

    std::string fit_layout_in_screens (std::string_view layout, std::span< const Ui_Rect > work_areas, float title)
    {
        std::vector< std::string > lines;

        for (std::size_t start = 0; start < layout.size ();)
        {
            std::size_t end = layout.find ('\n', start);
            end = end == std::string_view::npos ? layout.size () : end + 1;

            lines.emplace_back (layout.substr (start, end - start));
            start = end;
        }

        // The floating places first: their windows go with them.

        std::map< std::uint32_t, std::uint32_t > roots;                 // of every place
        std::map< std::uint32_t, Moved >         floating;              // by its root

        for (std::string & line : lines)
        {
            const std::size_t first = line.find_first_not_of (' ');

            if (first == std::string::npos || line.compare (first, 4, "Dock") != 0) continue;

            const std::uint32_t id     = read_id (line, " ID=0x");
            const std::uint32_t parent = read_id (line, " Parent=0x");

            roots[id] = parent ? roots[parent] : id;

            const auto position = read_pair (line, "Pos="), size = read_pair (line, "Size=");

            if (parent || line.compare (first, 9, "DockNode ") != 0 || !position || !size) continue;

            const Ui_Rect fitted = fit_in_screens ({ *position, *size }, work_areas, title);

            floating[id] = { fitted.position - *position, fitted.size, fitted.size != *size };

            write_pair (line, "Pos=",  fitted.position);
            write_pair (line, "Size=", fitted.size);
        }

        // Then the windows that are outside the main one: only they have "ViewportPos=".

        for (std::size_t i = 0; i < lines.size (); ++i)
        {
            if (!lines[i].starts_with ("[Window]")) continue;

            std::string * viewport = nullptr, * position = nullptr, * size = nullptr;
            std::uint32_t dock     = 0;

            for (std::size_t j = i + 1; j < lines.size () && !lines[j].starts_with ("["); ++j)
            {
                if      (lines[j].starts_with ("ViewportPos=")) viewport = &lines[j];
                else if (lines[j].starts_with ("Pos="))         position = &lines[j];
                else if (lines[j].starts_with ("Size="))        size     = &lines[j];
                else if (lines[j].starts_with ("DockId="))      dock     = read_id (lines[j], "DockId=0x");
            }

            if (!viewport) continue;

            const auto corner = read_pair (*viewport, "ViewportPos=");

            if (!corner) continue;

            if (const auto root = dock ? roots.find (dock) : roots.end (); root != roots.end ())
            {
                const auto moved = floating.find (root->second);

                if (moved == floating.end ()) continue;                 // inside the main window

                write_pair (*viewport, "ViewportPos=", *corner + moved->second.offset);

                // ImGui forgets a place with one window: then this is its size.
                if (size && dock == root->second && moved->second.is_reduced) write_pair (*size, "Size=", moved->second.size);

                continue;
            }

            const auto offset = position ? read_pair (*position, "Pos=") : std::nullopt;
            const auto extent = size     ? read_pair (*size,     "Size=") : std::nullopt;

            if (!offset || !extent) continue;

            const Ui_Rect fitted = fit_in_screens ({ *corner + *offset, *extent }, work_areas, title);

            write_pair (*viewport, "ViewportPos=", fitted.position - *offset);
            write_pair (*size,     "Size=",        fitted.size);
        }

        std::string result;

        for (const std::string & line : lines) result += line;

        return result;
    }

}
