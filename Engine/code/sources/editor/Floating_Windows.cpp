// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Floating_Windows.hpp"

#include "editor/Screen_Fit.hpp"

#include <SDL.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdio>
#include <vector>

namespace engine
{

    namespace
    {

        /// The least that the title of a window of Windows measures, at 100 %.
        constexpr float title_height = 23.f;

        std::vector< Ui_Rect > get_work_areas ()
        {
            std::vector< Ui_Rect > areas;

            for (int i = 0; i < SDL_GetNumVideoDisplays (); ++i)
            {
                SDL_Rect r;

                if (SDL_GetDisplayUsableBounds (i, &r) == 0) areas.push_back ({ { r.x, r.y }, { r.w, r.h } });
            }

            return areas;
        }

    }

    void Floating_Windows::load (std::string_view layout)
    {
        ImGuiIO & io = ImGui::GetIO ();

        if (file) io.IniFilename = file;
        file = nullptr;

        const std::string fitted = fit_layout_in_screens (layout, get_work_areas (), title_height);

        ImGui::LoadIniSettingsFromMemory (fitted.data (), fitted.size ());
        settling = 10;

        if (fitted == layout || !io.IniFilename) return;

        file           = io.IniFilename;
        io.IniFilename = nullptr;
        frames         = 30;                                    // the windows are in their places, and maximised, after them
        baseline.clear ();
    }

    void Floating_Windows::update ()
    {
        ImGuiContext & context = *ImGui::GetCurrentContext ();

        if (file && frames > 0)
        {
            if (--frames == 0) baseline = ImGui::SaveIniSettingsToMemory ();
        }
        else if (file && (context.SettingsDirtyTimer > 0.f || context.IO.WantSaveIniSettings))
        {
            context.IO.WantSaveIniSettings = false;

            if (baseline != ImGui::SaveIniSettingsToMemory ())
            {
                context.IO.IniFilename = file;
                file = nullptr;
                ImGui::MarkIniSettingsDirty ();
            }
        }

        // The panels of each window, in their order.

        std::map< ImGuiViewport *, std::vector< std::size_t > > windows;

        for (std::size_t i = 0; i < maximized.size (); ++i)
        {
            const ImGuiWindow * const panel = ImGui::FindWindowByName ((std::string("###") + Workspace::to_text (Workspace::Panel(i))).c_str ());

            if (!panel || !panel->WasActive || !panel->Viewport) continue;

            // A panel that is back in the main window has nothing maximised. Not while they are being placed.
            if (panel->Viewport == ImGui::GetMainViewport ()) { if (!settling) maximized[i].reset (); }
            else windows[panel->Viewport].push_back (i);
        }

        if (settling) --settling;

        for (const auto & [viewport, panels] : windows)
        {
            const auto         id     = std::uint32_t(reinterpret_cast< std::uintptr_t >(viewport->PlatformHandle));
            SDL_Window * const window = id ? SDL_GetWindowFromID (id) : nullptr;

            if (!window) continue;

            Seen &       state = seen[id];
            const Uint32 flags = SDL_GetWindowFlags (window);

            Ui_Rect now;
            int     x = 0, y = 0, width = 0, height = 0;

            SDL_GetWindowPosition (window, &x, &y);
            SDL_GetWindowSize     (window, &width, &height);
            now = { { x, y }, { width, height } };

            // A new window (also after the tools were hidden) is maximised when Windows has it in place.
            if (state.frames < 3)
            {
                if (++state.frames < 3) continue;

                state.normal = now;

                for (const std::size_t panel : panels)
                {
                    if (!maximized[panel]) continue;

                    state.normal = *maximized[panel];           // kept as it was: its screen may come back

                    const Ui_Rect seen_one = fit_in_screens (state.normal, get_work_areas (), title_height);

                    SDL_SetWindowPosition (window, int(seen_one.position.x), int(seen_one.position.y));
                    SDL_SetWindowSize     (window, int(seen_one.size.x),     int(seen_one.size.y));

                    // Its screen is not there: maximised in this one it would cover the editor. It goes on being
                    // maximised for the file until it is moved.
                    if (seen_one.position == state.normal.position && seen_one.size == state.normal.size) SDL_MaximizeWindow (window);
                    else                                                                                  state.away = seen_one;

                    break;
                }

                continue;
            }

            if (flags & SDL_WINDOW_MINIMIZED) continue;

            if (state.away && state.away->position == now.position && state.away->size == now.size) continue;

            state.away.reset ();

            // Dragged by its only tab, Dear ImGui moves the window as it is: it must not stay maximised. A tab
            // that is leaving others is another window, and does not count.
            if ((flags & SDL_WINDOW_MAXIMIZED) && context.MovingWindow && ImGui::IsMouseDragging (ImGuiMouseButton_Left)
                && context.MovingWindow->RootWindowDockTree == static_cast< ImGuiViewportP * >(viewport)->Window)
            {
                context.ActiveIdClickOffset.x = std::min (context.ActiveIdClickOffset.x, state.normal.size.x * 0.5f);    // under the mouse
                SDL_RestoreWindow (window);
                continue;
            }

            bool changed = false;

            if (flags & SDL_WINDOW_MAXIMIZED) changed = !maximized[panels.front ()];
            else
            {
                state.normal = now;
                for (const std::size_t panel : panels) changed |= maximized[panel].has_value ();
            }

            for (const std::size_t panel : panels) maximized[panel].reset ();

            if (flags & SDL_WINDOW_MAXIMIZED) maximized[panels.front ()] = state.normal;

            if (changed) ImGui::MarkIniSettingsDirty ();
        }
    }

    void Floating_Windows::write (ImGuiTextBuffer & text) const
    {
        for (std::size_t i = 0; i < maximized.size (); ++i)
        {
            if (!maximized[i]) continue;

            const Ui_Rect & normal = *maximized[i];

            text.appendf ("Maximized=%s,%d,%d,%d,%d\n", Workspace::to_text (Workspace::Panel(i)),
                          int(normal.position.x), int(normal.position.y), int(normal.size.x), int(normal.size.y));
        }
    }

    void Floating_Windows::read (std::string_view name, const char * value)
    {
        if (name != "Maximized") return;

        const std::string_view text (value);

        for (std::size_t i = 0; i < maximized.size (); ++i)
        {
            const std::string_view panel = Workspace::to_text (Workspace::Panel(i));

            if (!text.starts_with (panel) || text.size () <= panel.size () || text[panel.size ()] != ',') continue;

            int x = 0, y = 0, width = 0, height = 0;

            if (sscanf_s (value + panel.size (), ",%d,%d,%d,%d", &x, &y, &width, &height) == 4 && width > 0 && height > 0)
            {
                maximized[i] = Ui_Rect{ { x, y }, { width, height } };
            }
        }
    }

}
