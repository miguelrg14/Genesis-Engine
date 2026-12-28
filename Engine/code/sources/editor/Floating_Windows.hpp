// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "editor/Workspace.hpp"
#include "ui/Ui_Layout.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

struct ImGuiTextBuffer;

namespace engine
{

    /// What the editor keeps about the windows that are outside its main one, which are windows of the system.
    class Floating_Windows
    {
        struct Seen
        {
            int                      frames = 0;
            Ui_Rect                  normal;
            std::optional< Ui_Rect > away;                      // where it is while the screen it was maximised in is missing
        };

        // By the first panel of each window: the number of its place may not be the same the next time.
        // What is kept is its rectangle while it was not maximised.
        std::array< std::optional< Ui_Rect >, std::size_t(Workspace::Panel::count) > maximized;

        std::map< std::uint32_t, Seen > seen;                   // by the window of SDL

        std::string baseline;                                   // the layout with the places that were corrected
        const char * file   = nullptr;                          // editor.ini, while it is not written
        int          frames   = 0;                              // until the baseline is read
        int          settling = 0;                              // until the panels are in their windows

    public:

        /// Before a layout is loaded or made: what was maximised is not any more.
        void clear () { maximized.fill (std::nullopt); seen.clear (); settling = 10; }

        void maximize (Workspace::Panel panel, const Ui_Rect & normal) { maximized[std::size_t(panel)] = normal; }

        /// Loads a layout with its windows where they can be seen. Places that had to be corrected are not
        /// written until something is moved, so that they come back with their screen.
        void load (std::string_view layout);

        /// In every frame, after the panels.
        void update ();

        /// The lines of editor.ini.
        void write (ImGuiTextBuffer & text) const;
        void read  (std::string_view name, const char * value);
    };

}
