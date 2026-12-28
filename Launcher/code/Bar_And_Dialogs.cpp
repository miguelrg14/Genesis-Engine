// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>
#include <core/Version.hpp>

#include <algorithm>
#include <cmath>

namespace launcher_app
{

    namespace
    {

        constexpr const char * repository = "https://github.com/miguelrg14/Genesis-Engine";

        ImU32 glass () { return ui::color (ui::theme ().deep, ui::theme ().is_light () ? 0.84f : 0.72f); }

    }

    void Launcher_App::draw_bar (float width)
    {
        ImDrawList & canvas = *ImGui::GetWindowDrawList ();
        const auto & theme = ui::theme ();
        const ImVec2 at    = ImGui::GetMainViewport ()->Pos;

        ui::draw_paint (canvas, at, { at.x + width, at.y + std::floor (px (62.f)) }, theme, 0.55f, 0.f, 0, true);

        const float top = at.y + px (10.f), height = px (42.f);

        // The name.
        const float name_width = measure (17.f, "Genesis Engine", true).x + px (62.f);

        canvas.AddRectFilled ({ at.x + px (16.f), top }, { at.x + px (16.f) + name_width, top + height }, glass (), px (12.f));
        ui::draw_logo (canvas, { at.x + px (28.f), top + px (9.f) }, px (24.f));
        text (canvas, { at.x + px (62.f), top + px (9.f) }, 17.f, ui::color (theme.text), "Genesis Engine", true);

        // The two pages.
        struct Tab { const char * name; Icon icon; Tint tint; Page page; };

        const Tab tabs[] { { "Projects", Icon::project, Tint::orange, Page::projects }, { "Versions", Icon::layout, Tint::violet, Page::versions } };

        float widths[2], total = px (4.f);
        for (int i = 0; i < 2; ++i) { widths[i] = measure (15.f, tabs[i].name, true).x + px (60.f); total += widths[i] + px (4.f); }

        float x = std::floor (at.x + (width - total) * 0.5f);

        canvas.AddRectFilled ({ x, top }, { x + total, top + height }, glass (), px (12.f));
        x += px (4.f);

        for (int i = 0; i < 2; ++i)
        {
            const bool on = page == tabs[i].page || (page == Page::create && tabs[i].page == Page::projects);

            ImGui::SetCursorScreenPos ({ x, top + px (4.f) });

            if (ImGui::InvisibleButton (tabs[i].name, { widths[i], px (34.f) })) page = tabs[i].page;

            if (on)                          canvas.AddRectFilled ({ x, top + px (4.f) }, { x + widths[i], top + px (38.f) }, theme.is_light () ? IM_COL32_WHITE : ui::color (engine::mix_colors (theme.raised, theme.text, 0.06f)), px (9.f));
            else if (ImGui::IsItemHovered ()) canvas.AddRectFilled ({ x, top + px (4.f) }, { x + widths[i], top + px (38.f) }, ui::color (theme.raised, 0.7f), px (9.f));

            if (ImGui::IsItemFocused () && ImGui::GetIO ().NavVisible) canvas.AddRect ({ x, top + px (4.f) }, { x + widths[i], top + px (38.f) }, ui::color (theme.accent), px (9.f), px (2.f));

            ui::draw_row_icon (canvas, tabs[i].icon, { x + px (14.f), top + px (12.f) }, px (18.f), tabs[i].tint, on);
            text (canvas, { x + px (42.f), top + px (11.f) }, 15.f, ui::color (on ? theme.text : engine::mix_colors (theme.dim, theme.text, 0.35f)), tabs[i].name, on);

            x += widths[i] + px (4.f);
        }

        // At the right: an install, about and themes.
        const bool  shows_job = install_state.running && page != Page::versions;
        const float job = shows_job ? px (86.f) + measure (14.f, install_state.name).x : 0.f;
        const float right = at.x + width - px (16.f), left = right - px (92.f) - job;

        canvas.AddRectFilled ({ left, top }, { right, top + height }, glass (), px (12.f));

        if (shows_job)
        {
            float part = 0.f;

            { const std::lock_guard lock (guard); part = float(double(install_state.done) / double(install_state.total)); }

            paint_bar (canvas, { left + px (12.f), top + px (17.f) }, { left + px (76.f), top + px (25.f) }, part);
            text (canvas, { left + px (84.f), top + px (12.f) }, 14.f, ui::color (theme.text), install_state.name);
        }

        draw_launcher_notice (left - px (10.f), top);

        ImGui::SetCursorScreenPos ({ right - px (84.f), top + px (3.f) });
        if (ui::icon_button ("about", Icon::info, Tint::teal, "About", false, px (36.f))) ImGui::OpenPopup ("About");

        ImGui::SetCursorScreenPos ({ right - px (44.f), top + px (3.f) });
        if (ui::icon_button ("themes", Icon::palette, Tint::pink, "Colours, for this time", false, px (36.f))) ImGui::OpenPopup ("Themes");

        if (ImGui::BeginPopup ("Themes"))
        {
            for (const engine::Theme & each : themes.get_all ())
            {
                const ImVec2 where = ImGui::GetCursorScreenPos ();

                if (ImGui::Selectable (("          " + each.name).c_str (), each.name == theme_name, 0, { px (210.f), px (24.f) })) theme_name = each.name;

                ui::draw_gradient (*ImGui::GetWindowDrawList (), { where.x + px (2.f), where.y + px (4.f) }, { where.x + px (38.f), where.y + px (20.f) }, each, 1.f, px (5.f));
            }

            ImGui::EndPopup ();
        }

        if (ImGui::BeginPopup ("About"))
        {
            ImGui::PushFont (ui::bold (), 20.f);
            ImGui::TextUnformatted ("Genesis Launcher");
            ImGui::PopFont ();

            ui::hint (("Version " + engine::get_engine_version ().to_text () + ", MIT License").c_str ());
            ImGui::Spacing ();

            if (ui::big_button ("Guide", Icon::info, Tint::teal)) engine::platform::open_page (std::string(repository) + "#readme");
            ImGui::SameLine ();
            if (ui::big_button ("GitHub", Icon::globe, Tint::blue)) engine::platform::open_page (repository);

            ImGui::Separator ();

            bool         wanted = in_start_menu;
            const ImVec2 row    = ImGui::GetCursorScreenPos ();

            if (switch_at ("start menu", { row.x, row.y + px (3.f) }, wanted)) set_start_menu (wanted);

            ImGui::SameLine ();
            ImGui::TextUnformatted ("In the Start menu");

            ImGui::EndPopup ();
        }
    }

    float Launcher_App::draw_launcher_notice (float right, float top)
    {
        const Release * const newer = find_newer_launcher (releases, engine::get_engine_version (), shows_previews ());

        if (!newer) return 0.f;

        const std::string what  = "Launcher " + newer->version.to_text () + " is ready";
        const float       width = button_width (what.c_str ());

        // It only opens the page: the launcher never replaces itself.
        if (button_at ({ right - width, top + px (4.f) }, what.c_str (), Icon::globe, Tint::yellow, { width, px (34.f) }))
        {
            engine::platform::open_page (newer->page.empty () ? std::string(repository) + "/releases" : newer->page);
        }

        return width;
    }

    void Launcher_App::draw_dialogs ()
    {
        const auto center = [] (float width)
        {
            const ImGuiViewport & screen = *ImGui::GetMainViewport ();

            ImGui::SetNextWindowPos  ({ screen.Pos.x + screen.Size.x * 0.5f, screen.Pos.y + screen.Size.y * 0.5f }, ImGuiCond_Always, { 0.5f, 0.5f });
            ImGui::SetNextWindowSize ({ px (width), 0.f });
        };

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar;

        ImGui::PushStyleVar (ImGuiStyleVar_WindowPadding, { px (24.f), px (20.f) });

        // A project made with another version.
        if (question && !ImGui::IsPopupOpen ("##question")) ImGui::OpenPopup ("##question");

        center (520.f);

        if (ImGui::BeginPopupModal ("##question", nullptr, flags))
        {
            if (question)
            {
                const bool        newer = question->action == Open_Choice::Action::ask_newer;
                const std::string made  = question->made_with->to_text ();
                const Release * const release = release_of (*question->made_with);

                ImGui::PushFont (ui::bold (), 22.f);
                ui::icon_text (Icon::warning, Tint::yellow, ("Made with " + made + ".").c_str ());
                ImGui::PopFont ();

                ImGui::PushTextWrapPos (0.f);

                if (!newer) ImGui::TextUnformatted (("What " + made + " added may be lost when saving with " + question->engine + ".").c_str ());
                else        ImGui::TextUnformatted ((question->engine + " is newer. After saving with it, " + made + " may not read all of the project.").c_str ());

                ImGui::Spacing ();
                ui::hint ("A copy of the project is kept first, without its textures and models.");
                ImGui::PopTextWrapPos ();
                ImGui::Spacing ();

                bool done = false;

                if (release && !install_state.running)
                {
                    if (ui::big_button (("Install " + made).c_str (), Icon::down, Tint::green, { 0.f, px (38.f) }, ui::Button_Kind::primary))
                    {
                        install (*release);
                        page = Page::versions;
                        done = true;
                    }

                    ImGui::SameLine ();
                }

                if (ui::big_button ((newer ? "Open with " + question->engine : std::string("Open anyway")).c_str (), Icon::play, Tint::orange, { 0.f, px (38.f) }))
                {
                    const std::string folder = question_folder, engine = question->engine;

                    list.find_or_add (engine::platform::from_utf8 (folder)).accepted = accept_text (made, engine);
                    save_list ();

                    question.reset ();
                    ImGui::CloseCurrentPopup ();
                    open_project (folder);
                }

                ImGui::SameLine ();

                if (ui::big_button ("Cancel", Icon::close, Tint::red, { 0.f, px (38.f) }) || done || ImGui::IsKeyPressed (ImGuiKey_Escape))
                {
                    question.reset ();
                    ImGui::CloseCurrentPopup ();
                }
            }
            else ImGui::CloseCurrentPopup ();

            ImGui::EndPopup ();
        }

        // Removing a version.
        if (to_remove && !ImGui::IsPopupOpen ("##remove")) ImGui::OpenPopup ("##remove");

        center (420.f);

        if (ImGui::BeginPopupModal ("##remove", nullptr, flags))
        {
            if (to_remove)
            {
                ImGui::PushFont (ui::bold (), 22.f);
                ImGui::TextUnformatted (("Remove " + to_remove->to_text () + "?").c_str ());
                ImGui::PopFont ();

                ui::hint ("Its folder goes to the recycle bin. Your projects stay.");
                ImGui::Spacing ();

                const bool yes = ui::big_button ("Remove", Icon::trash, Tint::red, { 0.f, px (38.f) }, ui::Button_Kind::destroy);
                ImGui::SameLine ();
                const bool no = ui::big_button ("Keep it", Icon::close, Tint::blue, { 0.f, px (38.f) }) || ImGui::IsKeyPressed (ImGuiKey_Escape);

                if (yes) remove_version (*to_remove);
                if (yes || no) { to_remove.reset (); ImGui::CloseCurrentPopup (); }
            }

            ImGui::EndPopup ();
        }

        ImGui::PopStyleVar ();
    }

}
