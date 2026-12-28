// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>
#include <core/Project.hpp>

#include <algorithm>
#include <cmath>

namespace launcher_app
{

    namespace platform = engine::platform;

    void Launcher_App::draw_new_project (const ImVec2 & from, const ImVec2 & room)
    {
        ImDrawList & list_of = *ImGui::GetWindowDrawList ();
        const auto & theme   = ui::theme ();

        const float margin = px (24.f);
        const float side   = std::floor (std::min (px (408.f), room.x * 0.4f));
        const float width  = room.x - side - margin * 3.f;
        const float left   = from.x + margin, top = from.y + px (22.f);

        ImGui::SetCursorScreenPos ({ left, top });

        list_of.AddRectFilled ({ left, top }, { left + px (36.f), top + px (36.f) }, ui::color (theme.raised), px (9.f));

        if (ui::icon_button ("back", Icon::left, Tint::blue, "Back to the projects", false, px (36.f)) || (ImGui::IsKeyPressed (ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive ())) page = Page::projects;

        const float title = text (list_of, { left + px (50.f), top + px (3.f) }, 24.f, ui::color (theme.text), "New project", true).x;
        text (list_of, { left + px (66.f) + title, top + px (9.f) }, 15.f, ui::color (theme.dim), "What do you want to start from?", false, width - title - px (66.f));

        // ---- The templates.

        if (std::ranges::find (engines, new_engine, &Engine_Ref::name) == engines.end ())
        {
            const Engine_Ref * const fallback = default_engine ();
            new_engine = fallback ? fallback->name : "";
        }

        read_templates ();

        const auto picture_of = [&] (int i, const ImVec2 & a, const ImVec2 & b, float round)
        {
            const Picture * picture = &template_pictures[std::size_t(i)];

            // A version without the folder of templates still has its demo.
            if (!picture->texture && templates[std::size_t(i)].id == "orb-arena") picture = &arena;

            if (picture->texture) draw_picture     (list_of, *picture, a, b, round, ImDrawFlags_RoundCornersTop);
            else                  draw_empty_scene (list_of, a, b, round, ImDrawFlags_RoundCornersTop);
        };

        const float gap = px (16.f), wide = std::floor (std::min ((width - gap * 2.f) / 3.f, px (320.f)));
        const float picture_height = std::floor (wide * 0.5625f), high = picture_height + px (86.f), round = px (13.f);

        float below = top + px (56.f);

        for (int i = 0; i < int(templates.size ()); ++i)
        {
            const bool   on = chosen_template == i;
            const ImVec2 a (left + float(i % 3) * (wide + gap), top + px (56.f) + float(i / 3) * (high + gap)), b (a.x + wide, a.y + high), end (b.x, a.y + picture_height);

            below = b.y;

            ImGui::PushID (i);
            ImGui::SetCursorScreenPos (a);

            if (ImGui::InvisibleButton ("template", { wide, high })) chosen_template = i;

            const bool hovered = ImGui::IsItemHovered () || (ImGui::IsItemFocused () && ImGui::GetIO ().NavVisible);

            list_of.AddRectFilled (a, b, ui::color (on ? engine::chosen_ground (theme, Tint::green) : card_ground ()), round);

            picture_of (i, a, end, round);

            text (list_of, { a.x + px (14.f), end.y + px (11.f) }, 16.f, ui::color (theme.text), templates[std::size_t(i)].name, true, wide - px (28.f));
            text (list_of, { a.x + px (14.f), end.y + px (37.f) }, 13.f, ui::color (on ? engine::mix_colors (theme.dim, theme.text, 0.45f) : theme.dim), templates[std::size_t(i)].text, false, wide - px (28.f), true);

            if (on || hovered) list_of.AddRect (a, b, ui::color (theme.accent, on ? 1.f : 0.5f), round, px (2.f));

            ImGui::PopID ();
        }

        // ---- What it will be.

        const float  side_left = left + width + margin;
        const ImVec2 a (side_left, top), b (side_left + side, from.y + std::max (room.y - px (24.f), px (640.f)));
        const float  border = px (3.f);

        paint_frame (list_of, a, b, 1.5f, px (18.f), theme.window);

        const ImVec2 inner (a.x + border, a.y + border), picture_end (b.x - border, a.y + px (200.f));

        picture_of (chosen_template, inner, picture_end, px (15.f));

        const ImU32 solid = ui::color (theme.window), clear = ui::color (theme.window, 0.f);

        list_of.AddRectFilledMultiColor ({ inner.x, a.y + px (110.f) }, { picture_end.x, picture_end.y + 1.f }, clear, clear, solid, solid);

        const float x = a.x + px (24.f), inside = side - px (48.f);
        float       y = a.y + px (172.f);

        text (list_of, { x, y }, 26.f, ui::color (theme.text), templates[std::size_t(chosen_template)].name, true, inside);
        y += px (44.f);

        const ImU32 label = ui::color (engine::mix_colors (theme.dim, theme.text, 0.45f));
        const float field = px (40.f);

        ImGui::PushStyleVar (ImGuiStyleVar_FramePadding,  { px (13.f), (field - ImGui::GetFontSize ()) * 0.5f });
        ImGui::PushStyleVar (ImGuiStyleVar_FrameRounding, px (9.f) * style.corners);

        text (list_of, { x, y }, 14.f, label, "Name");
        ImGui::SetCursorScreenPos ({ x, y + px (23.f) });
        ui::edit_text ("##name", new_name, "My game", inside);
        y += px (80.f);

        text (list_of, { x, y }, 14.f, label, "Where");
        ImGui::SetCursorScreenPos ({ x, y + px (23.f) });
        ui::edit_text ("##where", new_where, "D:/Games", inside - px (108.f));

        if (button_at ({ x + inside - px (100.f), y + px (23.f) }, "Choose", Icon::folder, Tint::yellow, { px (100.f), field }))
        {
            if (const auto folder = platform::pick_folder ("Where to make the project")) new_where = platform::to_utf8 (*folder);
        }

        y += px (70.f);
        text (list_of, { x, y }, 13.f, ui::color (theme.dim), "It will be in " + new_where + "/" + engine::to_file_name (new_name), false, inside);
        y += px (30.f);

        text (list_of, { x, y }, 14.f, label, "Version of the engine");
        ImGui::SetCursorScreenPos ({ x, y + px (23.f) });
        ImGui::SetNextItemWidth (inside);

        if (ImGui::BeginCombo ("##engine", new_engine.empty () ? "None installed yet" : new_engine.c_str ()))
        {
            for (const Engine_Ref & engine : engines) if (ImGui::Selectable (engine.name.c_str (), engine.name == new_engine)) new_engine = engine.name;
            ImGui::EndCombo ();
        }

        ImGui::PopStyleVar (2);

        ImGui::SetCursorScreenPos ({ x, b.y - px (70.f) });
        ImGui::BeginDisabled (new_engine.empty () || new_name.empty ());

        if (ui::big_button ("Create and open", Icon::play, Tint::green, { inside, px (48.f) }, ui::Button_Kind::primary)) create_project ();

        ImGui::EndDisabled ();

        ImGui::SetCursorScreenPos ({ left, std::max (b.y, below) });
        ImGui::Dummy ({ 1.f, px (16.f) });
    }

}
