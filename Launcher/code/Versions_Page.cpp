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

    namespace
    {

        /// The box of a row with its icon, name and second line. Returns the corner of its right end.
        ImVec2 row (ImDrawList & list, const ImVec2 & at, float width, float height, Icon icon, Tint tint, const std::string & name,
                    const std::string & below, float taken, bool is_dim = false, bool is_chosen = false)
        {
            const auto & theme = ui::theme ();

            list.AddRectFilled (at, { at.x + width, at.y + height }, ui::color (is_chosen ? engine::chosen_ground (theme, tint) : card_ground ()), px (12.f));
            ui::draw_icon (list, icon, { at.x + px (20.f), at.y + (height - px (26.f)) * 0.5f }, px (26.f), ui::color (tint));

            text (list, { at.x + px (64.f), at.y + height * 0.5f - px (21.f) }, 17.f, ui::color (is_dim ? theme.dim : theme.text), name, true, width - px (80.f) - taken);
            text (list, { at.x + px (64.f), at.y + height * 0.5f + px (3.f) }, 13.f, ui::color (is_chosen ? engine::mix_colors (theme.dim, theme.text, 0.45f) : theme.dim), below, false, width - px (78.f) - taken);

            return { at.x + width - px (14.f), at.y + height * 0.5f };
        }

    }

    void Launcher_App::draw_versions (const ImVec2 & from, const ImVec2 & room)
    {
        ImDrawList & list_of = *ImGui::GetWindowDrawList ();
        const auto & theme   = ui::theme ();

        const float margin = px (24.f);
        const float notes_width = std::floor (std::min (px (432.f), room.x * 0.36f));
        const float width  = room.x - notes_width - margin * 3.f;
        const float left   = from.x + margin;
        float       top    = from.y + px (22.f);

        const auto heading = [&] (const char * title)
        {
            text (list_of, { left + px (4.f), top + px (5.f) }, 16.f, ui::color (theme.text), title, true);
        };

        // ---- What is being installed.

        if (install_state.running)
        {
            const float  height = px (118.f), border = px (3.f);
            const ImVec2 a (left, top), b (left + width, top + height);

            Phase         phase;
            std::uint64_t done, total;

            { const std::lock_guard lock (guard); phase = install_state.phase; done = install_state.done; total = install_state.total; }

            const bool  cancelling = install_worker.get_stop_token ().stop_requested ();
            const float part = float(double(done) / double(std::max< std::uint64_t > (total, 1)));

            // The download is most of the way.
            const float whole = phase == Phase::downloading ? part * 0.8f : phase == Phase::checking ? 0.82f : phase == Phase::unpacking ? 0.84f + part * 0.14f : 0.99f;

            const std::string what = cancelling                  ? "Cancelling..."
                                   : phase == Phase::downloading ? "Downloading: " + std::to_string (double(done) / 1e6).substr (0, std::to_string (done / 1000000).size () + 2) + " of " + say_size (total)
                                   : phase == Phase::checking    ? "Checking that it arrived whole"
                                   : phase == Phase::unpacking   ? "Unpacking" : "Almost there";

            paint_frame (list_of, a, b, 0.8f, px (16.f), engine::chosen_ground (theme, Tint::green));

            ui::draw_tile (list_of, Icon::down, { a.x + px (22.f), a.y + px (20.f) }, px (42.f), Tint::green);
            text (list_of, { a.x + px (78.f), a.y + px (19.f) }, 20.f, ui::color (theme.text), "Installing " + install_state.name, true);
            text (list_of, { a.x + px (78.f), a.y + px (46.f) }, 14.f, ui::color (engine::mix_colors (theme.dim, theme.text, 0.45f)), what);

            const std::string percent = std::to_string (int(whole * 100.f)) + " %";
            text (list_of, { b.x - px (132.f) - measure (22.f, percent, true).x, a.y + px (24.f) }, 22.f, ui::color (theme.text), percent, true);

            ImGui::BeginDisabled (cancelling);
            if (button_at ({ b.x - px (116.f), a.y + px (22.f) }, "Cancel", Icon::close, Tint::red, { px (98.f), px (36.f) })) cancel_install ();
            ImGui::EndDisabled ();

            paint_bar (list_of, { a.x + px (23.f), b.y - px (34.f) - border }, { b.x - px (23.f), b.y - px (22.f) - border }, whole);

            top += height + px (18.f);
        }

        // ---- On this computer.

        heading ("On this computer");

        const float build_width = button_width ("Add a build of yours");

        if (button_at ({ left + width - build_width, top }, "Add a build of yours", Icon::folder, Tint::yellow, { build_width, px (32.f) })) add_build ();

        top += px (42.f);

        if (engines.empty ())
        {
            text (list_of, { left + px (4.f), top }, 14.f, ui::color (theme.dim), "Nothing yet. Install a version below, or add a folder where you built the engine.", false, width, true);
            top += px (30.f);
        }

        const Engine_Ref * const chosen = default_engine ();

        for (std::size_t i = 0; i < engines.size (); ++i)
        {
            const Engine_Ref &  engine = engines[i];
            const Engine_Home & home   = homes[i];

            const auto opens = std::ranges::count_if (cards, [&] (const Card & card)
            {
                const auto known = std::ranges::find (list.all, card.info.folder, &Known_Project::folder);

                if (!card.info.exists || known == list.all.end ()) return false;

                // Only the ones that open without asking.
                const Open_Choice choice = choose (card.info.made_with, engines, settings.default_engine, known->version, known->accepted);

                return choice.action == Open_Choice::Action::open && choice.engine == engine.name;
            });

            const std::string projects = opens == 0 ? "" : "  \xC2\xB7  opens " + std::to_string (opens) + (opens == 1 ? " project" : " projects");

            const std::string below = engine.is_build ? "Built " + say_age (home.date) + "  \xC2\xB7  " + platform::to_utf8 (home.folder) + projects
                                                      : "Installed on " + say_date (home.date) + "  \xC2\xB7  " + say_size (home.size) + projects;

            const float  height = px (66.f);
            const ImVec2 at (left, top);

            ImGui::PushID (engine.name.c_str ());

            const ImVec2 end = row (list_of, at, width, height, engine.is_build ? Icon::script : Icon::cube, engine.is_build ? Tint::violet : Tint::blue, engine.name, below, px (40.f));

            float x = at.x + px (64.f) + measure (17.f, engine.name, true).x + px (10.f);

            if (engine.is_build) x += chip (list_of, { x, at.y + px (11.f) }, engine.version ? engine.version->to_text () : "development", ui::color (theme.raised)) + px (8.f);

            if (&engine == chosen) chip (list_of, { x, at.y + px (11.f) }, "For new projects", ui::color (theme.raised), Icon::star, Tint::yellow);

            ImGui::SetCursorScreenPos ({ end.x - px (28.f), end.y - px (15.f) });

            if (ui::icon_button ("more", Icon::more, Tint::blue, "What can be done with it", false, px (30.f))) ImGui::OpenPopup ("menu");

            if (ImGui::BeginPopup ("menu"))
            {
                if (ui::menu_item (Icon::star, Tint::yellow, "Use for new projects")) { settings.default_engine = engine.name; save_settings (); }
                if (ui::menu_item (Icon::folder, Tint::orange, "Show in the explorer")) platform::show_folder (home.folder);
                if (!engine.is_build && engine.version && ui::menu_item (Icon::check, Tint::green, "Check the files", nullptr, false, !is_checking)) check_files (*engine.version);

                ImGui::Separator ();

                if (engine.is_build)
                {
                    // Only off the list: the folder is of the user.
                    if (ui::menu_item (Icon::close, Tint::red, "Take off the list"))
                    {
                        std::erase_if (settings.builds, [&engine] (const Build & build) { return build.name == engine.name; });
                        save_settings ();
                        ImGui::EndPopup ();
                        ImGui::PopID ();
                        refresh_engines ();
                        return;
                    }
                }
                else if (ui::menu_item (Icon::trash, Tint::red, "Remove")) to_remove = engine.version;

                ImGui::EndPopup ();
            }

            ImGui::PopID ();
            top += height + px (8.f);
        }

        // ---- On GitHub.

        top += px (10.f);
        heading (test_source.empty () ? "On GitHub" : "In the test folder");

        {
            float x = left + width - px (30.f);

            ImGui::SetCursorScreenPos ({ x, top });
            if (ui::icon_button ("refresh", Icon::rotate, Tint::teal, "Look again", false, px (30.f))) refresh_releases (true);

            x -= px (48.f);

            if (switch_at ("previews", { x, top + px (5.f) }, settings.previews)) save_settings ();

            x -= measure (14.f, "Show previews").x + px (8.f);
            text (list_of, { x, top + px (6.f) }, 14.f, ui::color (theme.dim), "Show previews");
        }

        top += px (40.f);

        if (!test_source.empty ())
        {
            const std::string strip = "Test versions from " + platform::to_utf8 (test_source);

            list_of.AddRectFilled ({ left, top }, { left + width, top + px (32.f) }, ui::color (ui::tone (theme.get (Tint::yellow), 0.2f)), px (8.f));
            ui::draw_icon (list_of, Icon::warning, { left + px (10.f), top + px (8.f) }, px (16.f), ui::color (Tint::yellow));
            text (list_of, { left + px (34.f), top + px (7.f) }, 14.f, ui::color (theme.text), strip, false, width - px (44.f));
            top += px (40.f);
        }

        const bool usable = find_newest (releases, shows_previews ()) != nullptr;

        for (const std::string & state : { releases_state, is_fetching && releases.empty () ? std::string("Looking...") : std::string{},
                                           !is_fetching && releases_state.empty () && !usable ? std::string("There is no version to install yet.") : std::string{} })
        {
            if (state.empty ()) continue;

            ui::draw_icon (list_of, Icon::info, { left + px (4.f), top + px (1.f) }, px (16.f), ui::color (Tint::teal));
            top += text (list_of, { left + px (28.f), top }, 14.f, ui::color (theme.text), state, false, width - px (32.f), true).y + px (10.f);
        }

        // The chosen one, or the first that is seen.
        const Release * shown = nullptr;

        for (const Release & release : releases)
        {
            if (release.is_preview && !shows_previews ()) continue;
            if (!shown || selected_release == release.version.to_text ()) shown = &release;
        }

        for (const Release & release : releases)
        {
            if (release.is_preview && !shows_previews ()) continue;

            const std::string name = release.version.to_text ();

            const bool installed = std::ranges::any_of (engines, [&release] (const Engine_Ref & engine) { return !engine.is_build && engine.version == release.version; });

            const float  height = px (release.is_usable ? 66.f : 60.f);
            const ImVec2 at (left, top);

            const std::int64_t date = seconds_of (release.date);

            const std::string below = !release.is_usable ? say_date (date, true) + (release.version.major < 3 ? "  \xC2\xB7  only a demo, from before there were projects" : "  \xC2\xB7  its file cannot be checked")
                                    : say_date (date, true) + "  \xC2\xB7  " + say_size (release.size) + (release.is_preview ? "  \xC2\xB7  may break: a copy of the project is kept" : "");

            const float action = button_width (release.is_usable ? "Installed" : "See on GitHub");

            ImGui::PushID (name.c_str ());

            ImGui::SetCursorScreenPos (at);
            ImGui::SetNextItemAllowOverlap ();
            if (ImGui::InvisibleButton ("notes", { width, height })) selected_release = name;

            const ImVec2 end = row (list_of, at, width, height, Icon::cube, release.is_preview ? Tint::pink : Tint::blue, name, below, action, !release.is_usable);

            if (shown == &release && !release.notes.empty ()) list_of.AddRect (at, { at.x + width, at.y + height }, ui::color (theme.accent, 0.6f), px (12.f), px (1.5f));

            if (release.is_preview) chip (list_of, { at.x + px (74.f) + measure (17.f, name, true).x, at.y + height * 0.5f - px (22.f) }, "Preview", ui::color (theme.raised));

            const ImVec2 place (end.x - action, end.y - px (17.f));

            if (!release.is_usable)
            {
                if (button_at (place, "See on GitHub", Icon::globe, Tint::teal, { action, px (32.f) })) platform::open_page (release.page);
            }
            else if (installed)
            {
                ui::draw_icon (list_of, Icon::check, { place.x + px (14.f), end.y - px (8.f) }, px (16.f), ui::color (Tint::green));
                text (list_of, { place.x + px (38.f), end.y - px (10.f) }, 15.f, ui::color (theme.dim), "Installed");
            }
            else
            {
                ImGui::BeginDisabled (install_state.running);
                if (button_at (place, "Install", Icon::down, Tint::green, { action, px (34.f) })) install (release);
                ImGui::EndDisabled ();
            }

            ImGui::PopID ();
            top += height + px (8.f);
        }

        const float page_end = top;

        // ---- The notes of the chosen one.

        const float  notes_left = left + width + margin;
        const float  round = px (16.f);
        const ImVec2 a (notes_left, from.y + px (22.f)), b (notes_left + notes_width, from.y + room.y - px (24.f));

        list_of.AddRectFilled (a, b, ui::color (card_ground ()), round);
        ui::draw_paint (list_of, a, { b.x, a.y + px (104.f) }, theme, 1.f, round, ImDrawFlags_RoundCornersTop);

        const ImU32 solid = ui::color (card_ground ()), clear = ui::color (card_ground (), 0.f);

        list_of.AddRectFilledMultiColor (a, { b.x, a.y + px (105.f) }, clear, clear, solid, solid);

        const float x = a.x + px (24.f), inside = notes_width - px (48.f);

        ImGui::SetCursorScreenPos ({ a.x, a.y + px (82.f) });

        ImGui::PushStyleVar (ImGuiStyleVar_WindowPadding, { 0.f, 0.f });

        if (ImGui::BeginChild ("##notes", { notes_width, std::max (b.y - a.y - px (82.f) - px (70.f), px (40.f)) }))
        {
            ImDrawList & notes_list = *ImGui::GetWindowDrawList ();
            float y = ImGui::GetCursorScreenPos ().y;
            const float start = y;

            const auto line = [&] (float at, float size, ImU32 color, const std::string & what, bool bold = false)
            {
                y += text (notes_list, { at, y }, size, color, what, bold, inside - (at - x), true).y;
            };

            if (!shown) line (x, 15.f, ui::color (theme.dim), "The notes of the versions appear here.");
            else
            {
                line (x, 25.f, ui::color (theme.text), "What is new in " + shown->version.to_text (), true);
                y += px (3.f);
                line (x, 14.f, ui::color (theme.dim), say_date (seconds_of (shown->date), true));
                y += px (6.f);

                const Tint tints[] { Tint::violet, Tint::blue, Tint::teal, Tint::yellow, Tint::pink, Tint::orange };
                int        point = 0;

                const std::vector< Note > notes = read_notes (shown->notes);

                for (const Note & note : notes)
                {
                    if (note.kind == Note::Kind::title) { y += px (16.f); line (x, 17.f, ui::color (theme.text), note.text, true); }
                    else if (note.kind == Note::Kind::point)
                    {
                        y += px (10.f);
                        notes_list.AddRectFilled ({ x, y + px (6.f) }, { x + px (9.f), y + px (15.f) }, ui::color (tints[point++ % 6]), px (3.f));
                        line (x + px (21.f), 15.f, ui::color (theme.text), note.text);
                    }
                    else { y += px (8.f); line (x, 14.f, ui::color (theme.dim), note.text); }
                }

                if (notes.empty ()) { y += px (12.f); line (x, 14.f, ui::color (theme.dim), "This version has no notes."); }
            }

            ImGui::SetCursorScreenPos ({ x, start });
            ImGui::Dummy ({ 1.f, y - start });
        }

        ImGui::EndChild ();
        ImGui::PopStyleVar ();

        if (shown && !shown->page.empty () && button_at ({ x, b.y - px (58.f) }, "All the notes on GitHub", Icon::globe, Tint::teal, { 0.f, px (36.f) })) platform::open_page (shown->page);

        ImGui::SetCursorScreenPos ({ left, page_end });
        ImGui::Dummy ({ 1.f, px (8.f) });
    }

}
