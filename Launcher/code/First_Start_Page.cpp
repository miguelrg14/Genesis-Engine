// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <algorithm>
#include <cmath>

namespace launcher_app
{

    void Launcher_App::draw_first_start (const ImVec2 & from, const ImVec2 & room)
    {
        ImDrawList & list_of = *ImGui::GetWindowDrawList ();
        const auto & theme   = ui::theme ();

        ui::draw_paint (list_of, from, { from.x + room.x, from.y + room.y }, theme, 1.5f, 0.f, 0, true);

        const ImVec2 size (std::min (px (1000.f), room.x - px (40.f)), std::min (px (560.f), room.y - px (40.f)));
        const ImVec2 a (std::floor (from.x + (room.x - size.x) * 0.5f), std::floor (from.y + (room.y - size.y) * 0.5f)), b (a.x + size.x, a.y + size.y);
        const float  round = px (26.f);

        for (int i = 5; i > 0; --i) list_of.AddRectFilled ({ a.x - px (6.f * float(i)), a.y - px (6.f * float(i) - 14.f) }, { b.x + px (6.f * float(i)), b.y + px (6.f * float(i) + 14.f) }, IM_COL32(0, 0, 0, 11), round + px (6.f * float(i)));

        list_of.AddRectFilled (a, b, ui::color (theme.window), round);

        const float picture_left = b.x - std::floor (size.x * 0.47f);

        draw_picture (list_of, sunset, { picture_left, a.y }, b, round, ImDrawFlags_RoundCornersRight);

        const ImU32 solid = ui::color (theme.window), clear = ui::color (theme.window, 0.f);

        list_of.AddRectFilledMultiColor ({ picture_left - 1.f, a.y }, { picture_left + px (200.f), b.y }, solid, clear, clear, solid);

        const float x = a.x + px (52.f), inside = std::min (px (460.f), picture_left - x + px (40.f));
        float       y = a.y + px (50.f);

        ui::draw_logo (list_of, { x, y }, px (44.f));
        text (list_of, { x + px (58.f), y + px (9.f) }, 20.f, ui::color (theme.text), "Genesis Engine", true);
        y += px (78.f);

        text (list_of, { x, y }, 44.f, ui::color (theme.text), "Make a game.", true);
        text (list_of, { x, y + px (50.f) }, 44.f, ui::color (theme.text), "Start in a minute.", true);
        y += px (116.f);

        text (list_of, { x, y }, 16.f, ui::color (engine::mix_colors (theme.dim, theme.text, 0.45f)),
              "This gets the engine and opens its demo, a small arena that you can play and take apart.", false, std::min (inside, px (430.f)), true);
        y += px (76.f);

        const Release * const newest = find_newest (releases, shows_previews ());

        if (install_state.running)
        {
            std::uint64_t done, total;
            Phase         phase;

            { const std::lock_guard lock (guard); done = install_state.done; total = install_state.total; phase = install_state.phase; }

            const float part = float(double(done) / double(std::max< std::uint64_t > (total, 1)));

            text (list_of, { x, y }, 17.f, ui::color (theme.text), phase == Phase::downloading ? "Downloading " + install_state.name + ": " + say_size (done) + " of " + say_size (total) : "Installing " + install_state.name, true, inside - px (110.f));
            paint_bar (list_of, { x, y + px (34.f) }, { x + inside - px (120.f), y + px (46.f) }, phase == Phase::downloading ? part * 0.8f : 0.9f);

            if (button_at ({ x + inside - px (100.f), y + px (20.f) }, "Cancel", Icon::close, Tint::red, { px (98.f), px (36.f) })) cancel_install ();
        }
        else if (newest)
        {
            if (button_at ({ x, y }, "Install and open the demo", Icon::play, Tint::green, { px (292.f), px (54.f) }, ui::Button_Kind::primary))
            {
                opens_demo_after = true;
                install (*newest);
            }

            text (list_of, { x, y + px (64.f) }, 14.f, ui::color (theme.dim), "Version " + newest->version.to_text () + "  \xC2\xB7  " + say_size (newest->size) + "  \xC2\xB7  goes in your user folder, without administrator", false, inside);
        }
        else
        {
            text (list_of, { x, y }, 17.f, ui::color (theme.text), is_fetching ? "Looking for the newest version..." : "There is no version to install yet.", true);

            if (!releases_state.empty ()) text (list_of, { x, y + px (30.f) }, 14.f, ui::color (theme.dim), releases_state, false, inside, true);
            else if (!is_fetching && button_at ({ x, y + px (34.f) }, "Look again", Icon::rotate, Tint::teal, { 0.f, px (36.f) })) refresh_releases (true);
        }

        y += px (118.f);

        ImGui::BeginDisabled (install_state.running);

        if (button_at ({ x, y }, "Choose a version", Icon::layout, Tint::violet, { 0.f, px (38.f) })) { dismissed_first = true; page = Page::versions; }

        const float taken = ImGui::GetItemRectSize ().x + px (10.f);

        if (button_at ({ x + taken, y }, "I have a build", Icon::folder, Tint::yellow, { 0.f, px (38.f) })) add_build ();

        ImGui::EndDisabled ();

        y += px (54.f);

        bool wanted = in_start_menu;

        if (switch_at ("start menu", { x, y + px (2.f) }, wanted)) set_start_menu (wanted);

        text (list_of, { x + px (46.f), y + px (3.f) }, 14.f, ui::color (theme.dim), "Keep it in the Start menu");
    }

}
