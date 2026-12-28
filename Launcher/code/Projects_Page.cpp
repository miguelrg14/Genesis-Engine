// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>
#include <core/Version.hpp>

#include <algorithm>
#include <cmath>

namespace launcher_app
{

    namespace platform = engine::platform;

    void Launcher_App::draw_projects (const ImVec2 & from, const ImVec2 & room)
    {
        ImDrawList & list_of = *ImGui::GetWindowDrawList ();
        const auto & theme   = ui::theme ();

        const float margin = px (24.f), width = room.x - margin * 2.f - ImGui::GetStyle ().ScrollbarSize * 0.f;
        const float left   = from.x + margin;
        float       top    = from.y + px (22.f);

        // The cards in the chosen order.
        std::vector< Card > shown;
        {
            std::vector< Project_Info > infos;
            for (const Card & card : cards) if (matches (card.info, search)) infos.push_back (card.info);

            sort_projects (infos, by_name);

            for (const Project_Info & info : infos) shown.push_back (*std::ranges::find (cards, info.folder, [] (const Card & card) { return card.info.folder; }));
        }

        // What opens it, to say it on the card.
        const auto label_of = [this] (const Project_Info & info, std::optional< Icon > & icon, Tint & tint) -> std::string
        {
            const auto known = std::ranges::find (list.all, info.folder, &Known_Project::folder);
            const std::string wanted = known == list.all.end () ? "" : known->version;

            const Open_Choice choice = choose (info.made_with, engines, settings.default_engine, wanted, known == list.all.end () ? "" : known->accepted);

            const auto engine = std::ranges::find (engines, choice.engine, &Engine_Ref::name);

            if (engine != engines.end () && engine->is_build) { icon = Icon::script; tint = Tint::violet; return engine->name; }

            if (choice.action != Open_Choice::Action::open && choice.made_with) { icon = Icon::warning; tint = Tint::yellow; return "Made with " + info.made_with; }

            return info.made_with.empty () ? "Before 3.0.0" : info.made_with;
        };

        // ---- Where you left it.

        const Card * last = nullptr;

        for (const Card & card : cards) if (card.info.exists && card.info.opened > 0 && (!last || card.info.opened > last->info.opened)) last = &card;

        if (last && !search[0])
        {
            const float  height = px (222.f), round = px (18.f), border = px (3.f);
            const ImVec2 a (left, top), b (left + width, top + height);

            paint_frame (list_of, a, b, 0.8f, round, theme.window);

            const ImVec2 inner_a (a.x + border, a.y + border), inner_b (b.x - border, b.y - border);
            const float  picture_left = std::max (inner_a.x + px (240.f), inner_b.x - std::max (px (840.f), width * 0.68f));

            if (last->picture.texture) draw_picture     (list_of, last->picture, { picture_left, inner_a.y }, inner_b, round - border, ImDrawFlags_RoundCornersRight);
            else                       draw_empty_scene (list_of, { picture_left, inner_a.y }, inner_b, round - border, ImDrawFlags_RoundCornersRight);

            const ImU32 solid = ui::color (theme.window), clear = ui::color (theme.window, 0.f);

            list_of.AddRectFilledMultiColor ({ picture_left - 1.f, inner_a.y }, { std::min (picture_left + px (400.f), inner_b.x), inner_b.y }, solid, clear, clear, solid);

            const float x = a.x + px (28.f);

            text (list_of, { x, a.y + px (20.f) }, 14.f, ui::color (engine::mix_colors (theme.dim, theme.text, 0.3f)), "Where you left it, " + [&] { std::string age = say_age (last->info.opened); age[0] = char(std::tolower (age[0])); return age; } ());
            text (list_of, { x, a.y + px (42.f) }, 36.f, ui::color (theme.text), last->info.name, true, px (460.f));

            std::optional< Icon > icon;
            Tint                  tint = Tint::blue;
            const std::string     version = label_of (last->info, icon, tint);

            const float chip_width = chip (list_of, { x, a.y + px (96.f) }, version, ui::color (theme.raised), icon, tint);
            text (list_of, { x + chip_width + px (8.f), a.y + px (99.f) }, 14.f, ui::color (theme.dim), last->info.folder, false, px (440.f) - chip_width);

            ImGui::PushID ("last");

            if (button_at ({ x, a.y + px (144.f) }, "Open", Icon::play, Tint::green, { px (150.f), px (44.f) }, ui::Button_Kind::primary)) open_project (last->info.folder);

            if (button_at ({ x + px (160.f), a.y + px (144.f) }, "Show in the explorer", Icon::folder, Tint::yellow, { 0.f, px (44.f) })) platform::show_folder (platform::from_utf8 (last->info.folder));

            ImGui::PopID ();

            top += height + px (18.f);
        }

        // ---- The row over the grid.

        const float row = px (36.f);

        const float title = text (list_of, { left, top + px (5.f) }, 19.f, ui::color (theme.text), "Your projects", true).x;
        text (list_of, { left + title + px (12.f), top + px (8.f) }, 15.f, ui::color (theme.dim), std::to_string (shown.size ()));

        float x = left + width;

        const float new_width = button_width ("New project"), add_width = button_width ("Add a folder");

        x -= new_width;
        if (button_at ({ x, top }, "New project", Icon::plus, Tint::green, { new_width, row })) page = Page::create;

        x -= add_width + px (10.f);
        if (button_at ({ x, top }, "Add a folder", Icon::folder, Tint::yellow, { add_width, row }))
        {
            if (const auto folder = platform::pick_folder ("The folder of a project")) add_folder (*folder);
        }

        ImGui::PushStyleVar (ImGuiStyleVar_FramePadding, { px (12.f), (row - ImGui::GetFontSize ()) * 0.5f });

        x -= px (170.f);
        ImGui::SetCursorScreenPos ({ x, top });
        ImGui::SetNextItemWidth (px (160.f));

        if (ImGui::BeginCombo ("##order", by_name ? "Name" : "Last opened"))
        {
            if (ImGui::Selectable ("Last opened", !by_name)) by_name = false;
            if (ImGui::Selectable ("Name",         by_name)) by_name = true;
            ImGui::EndCombo ();
        }

        x -= px (220.f);
        ImGui::SetCursorScreenPos ({ x, top });
        ImGui::SetNextItemWidth (px (210.f));
        ui::search ("find", search, sizeof(search), "Search");

        ImGui::PopStyleVar ();

        top += row + px (14.f);

        if (shown.empty ())
        {
            ImGui::SetCursorScreenPos ({ left, top + px (20.f) });
            ImGui::BeginChild ("##nothing", { width, px (260.f) });
            ui::empty_state (Icon::project, search[0] ? "Nothing with that name" : "No projects yet", search[0] ? "Search looks in names and folders." : "Make one, add a folder, or drop one on this window.");
            ImGui::EndChild ();
            return;
        }

        // ---- The grid.

        const float gap     = px (16.f);
        const int   columns = std::max (1, int((width + gap) / (px (284.f) + gap)));
        const float wide    = std::floor ((width - gap * float(columns - 1)) / float(columns));
        const float picture_height = std::floor (std::min (wide * 0.45f, px (132.f)));
        const float high    = picture_height + px (62.f);
        const float round   = px (12.f);

        for (int i = 0; i < int(shown.size ()); ++i)
        {
            const Card &         card = shown[std::size_t(i)];
            const Project_Info & info = card.info;

            const ImVec2 a (left + float(i % columns) * (wide + gap), top + float(i / columns) * (high + gap));
            const ImVec2 b (a.x + wide, a.y + high), picture_end (b.x, a.y + picture_height);

            ImGui::PushID (info.folder.c_str ());

            ImGui::SetCursorScreenPos (a);
            ImGui::SetNextItemAllowOverlap ();

            const bool clicked = ImGui::InvisibleButton ("card", { wide, high });
            const bool hovered = ImGui::IsMouseHoveringRect (a, b) && ImGui::IsWindowHovered (ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            const bool focused = ImGui::IsItemFocused () && ImGui::GetIO ().NavVisible;
            const bool is_on   = (hovered || focused) && info.exists;

            if (info.exists && ((clicked && ImGui::IsKeyPressed (ImGuiKey_Enter, false)) || (ImGui::IsItemHovered () && ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left)))) open_project (info.folder);

            list_of.AddRectFilled (a, b, ui::color (is_on ? engine::chosen_ground (theme, Tint::blue) : card_ground ()), round);

            if (!info.exists)
            {
                list_of.AddRectFilled (a, picture_end, ui::color (theme.raised), round, ImDrawFlags_RoundCornersTop);
                ui::draw_icon (list_of, Icon::folder, { a.x + wide * 0.5f - px (15.f), a.y + picture_height * 0.5f - px (28.f) }, px (30.f), ui::color (theme.dim));
                text (list_of, { a.x + (wide - measure (14.f, "The folder is not there").x) * 0.5f, a.y + picture_height * 0.5f + px (10.f) }, 14.f, ui::color (theme.dim), "The folder is not there");
            }
            else
            {
                if (card.picture.texture) draw_picture     (list_of, card.picture, a, picture_end, round, ImDrawFlags_RoundCornersTop);
                else                      draw_empty_scene (list_of, a, picture_end, round, ImDrawFlags_RoundCornersTop);

                if (is_on)
                {
                    list_of.AddRectFilled (a, picture_end, ui::color (theme.deep, 0.35f), round, ImDrawFlags_RoundCornersTop);

                    const float  pill = measure (15.f, "Open", true).x + px (54.f);
                    const ImVec2 at (a.x + (wide - pill) * 0.5f, a.y + picture_height * 0.5f - px (19.f));

                    ImGui::SetCursorScreenPos (at);
                    if (ImGui::InvisibleButton ("open", { pill, px (38.f) })) open_project (info.folder);

                    list_of.AddRectFilled (at, { at.x + pill, at.y + px (38.f) }, ui::color (theme.deep, ImGui::IsItemHovered () ? 0.96f : 0.86f), px (10.f));
                    ui::draw_icon (list_of, Icon::play, { at.x + px (16.f), at.y + px (11.f) }, px (16.f), ui::color (Tint::green));
                    text (list_of, { at.x + px (40.f), at.y + px (9.f) }, 15.f, ui::color (theme.text), "Open", true);
                }

                std::optional< Icon > icon;
                Tint                  tint = Tint::blue;
                const std::string     version = label_of (info, icon, tint);

                // Over a picture, always on glass.
                chip (list_of, { a.x + px (8.f), picture_end.y - px (31.f) }, version, ui::color (theme.deep, theme.is_light () ? 0.86f : 0.76f), icon, tint);
            }

            if (is_on) list_of.AddRect (a, b, ui::color (theme.accent), round, px (2.f));

            const float words = wide - px (13.f) - (info.exists ? px (44.f) : px (140.f));

            text (list_of, { a.x + px (13.f), picture_end.y + px (10.f) }, 16.f, ui::color (info.exists ? theme.text : theme.dim), info.name, true, words);
            text (list_of, { a.x + px (13.f), picture_end.y + px (35.f) }, 13.f, ui::color (is_on ? engine::mix_colors (theme.dim, theme.text, 0.45f) : theme.dim),
                  info.exists ? say_age (info.opened) + "  \xC2\xB7  " + info.folder : info.folder, false, words);

            if (!info.exists)
            {
                if (button_at ({ b.x - px (130.f), picture_end.y + px (15.f) }, "Find it", Icon::search, Tint::teal, { px (88.f), px (32.f) }))
                {
                    if (const auto folder = platform::pick_folder ("Where is " + info.name + " now?"))
                    {
                        std::error_code error;

                        if (!fs::is_regular_file (*folder / "project.json", error)) say ("That folder has no project.json.", true);
                        else
                        {
                            std::erase_if (list.all, [&info] (const Known_Project & known) { return known.folder == info.folder; });
                            std::erase (recent, info.folder);
                            add_folder (*folder);
                        }
                    }
                }
            }

            ImGui::SetCursorScreenPos ({ b.x - px (36.f), picture_end.y + px (17.f) });

            if (ui::icon_button ("more", Icon::more, Tint::blue, nullptr, false, px (28.f))) ImGui::OpenPopup ("menu");

            if (ImGui::IsItemFocused () && ImGui::IsKeyPressed (ImGuiKey_Menu)) ImGui::OpenPopup ("menu");

            if (ImGui::BeginPopup ("menu"))
            {
                if (info.exists && ui::begin_menu (Icon::project, Tint::orange, "Open with", !engines.empty ()))
                {
                    for (const Engine_Ref & each : engines)
                    {
                        if (ui::menu_item (each.is_build ? Icon::script : Icon::cube, each.is_build ? Tint::violet : Tint::blue, each.name.c_str ())) open_with (info.folder, each.name);
                    }

                    ImGui::EndMenu ();
                }

                if (info.exists && ui::menu_item (Icon::folder, Tint::yellow, "Show in the explorer")) platform::show_folder (platform::from_utf8 (info.folder));

                ImGui::Separator ();

                // Only off the list: no file is touched.
                if (ui::menu_item (Icon::close, Tint::red, "Take off the list"))
                {
                    list.find_or_add (platform::from_utf8 (info.folder)).hidden = now_seconds ();
                    save_list ();
                    scan_projects ();
                }

                ImGui::EndPopup ();
            }

            ImGui::PopID ();
        }

        // The page is as long as its last row.
        ImGui::SetCursorScreenPos ({ left, top + float((shown.size () + std::size_t(columns) - 1) / std::size_t(columns)) * (high + gap) - gap });
        ImGui::Dummy ({ 1.f, px (6.f) });
    }

}
