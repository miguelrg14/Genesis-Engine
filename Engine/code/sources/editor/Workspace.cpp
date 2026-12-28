// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Toolbar_Fit.hpp"
#include "editor/Workspace.hpp"

#include "Asset_Browser.hpp"
#include "Console_View.hpp"
#include "Hierarchy_View.hpp"
#include "Inspector_View.hpp"
#include "First_Steps_View.hpp"
#include "Floating_Windows.hpp"
#include "Material_View.hpp"
#include "Animation_View.hpp"
#include "Layout_Text.hpp"
#include "Notices.hpp"
#include "Palette_View.hpp"
#include "Preferences_View.hpp"
#include "Profiler_View.hpp"
#include "Script_Help_View.hpp"
#include "scripting/Script_Help.hpp"
#include "Project_View.hpp"
#include "Scene_View.hpp"
#include "systems/Render_System.hpp"
#include "systems/Ui_System.hpp"
#include "Stats_View.hpp"
#include "Theme_Library.hpp"
#include "Paints.hpp"
#include "Thumbnails.hpp"
#include "Widgets.hpp"
#include "World_View.hpp"
#include "core/Version.hpp"
#include "launcher/Versions.hpp"
#include "renderer/Texture.hpp"
#include "core/Console.hpp"
#include "core/Kernel.hpp"
#include "core/Input.hpp"
#include "core/Log.hpp"
#include "core/Log_History.hpp"
#include "scripting/Cs_Runtime.hpp"
#include "core/Platform.hpp"
#include "core/Profiler.hpp"
#include "core/Project.hpp"
#include "core/User_Files.hpp"
#include "core/Window.hpp"
#include "ecs/Registry.hpp"
#include "editor/Actions.hpp"
#include "editor/Editor.hpp"
#include "resources/Resource_Manager.hpp"
#include "scene/Scene.hpp"
#include "systems/Debug_UI_System.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

namespace engine
{

    namespace
    {

        using Panel  = Workspace::Panel;
        using Layout = Workspace::Layout;

        constexpr std::size_t panel_count  = std::size_t(Panel::count);
        constexpr std::size_t layout_count = std::size_t(Layout::count);

        struct Panel_Info  { const char * name; Icon icon; Tint tint; };
        struct Layout_Info { const char * name; const char * help; };

        constexpr Panel_Info panels[panel_count]
        {
            { "Scene",     Icon::scene,     Tint::yellow },
            { "Hierarchy", Icon::hierarchy, Tint::teal   },
            { "Inspector", Icon::inspector, Tint::pink   },
            { "World",     Icon::world,     Tint::orange },
            { "Assets",    Icon::assets,    Tint::blue   },
            { "Console",   Icon::console,   Tint::green  },
            { "Profiler",  Icon::profiler,  Tint::violet },
            { "Stats",     Icon::stats,     Tint::red    },
            { "Project",   Icon::project,   Tint::orange },
            { "Material",  Icon::material,  Tint::pink   },
            { "Animation", Icon::animation, Tint::pink   },
        };

        constexpr Layout_Info layouts[layout_count]
        {
            { "Classic",  "The scene in the middle and everything around it" },
            { "Director", "A wide scene, the rest in one column"             },
            { "Artist",   "The assets in a tall column"                      },
            { "Engineer", "Profiler, console and stats at hand"              },
            { "Stage",    "Only the scene"                                   },
            { "Two screens", "The tools in a window of their own, maximised on the other screen" },
        };

        constexpr ImGuiWindowFlags bar_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar
                                             | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNavFocus;

        /// "scenes/arena.json" to "arena".
        std::string scene_name (const Scene & scene)
        {
            return scene.get_path ().empty () ? "New scene" : std::filesystem::path(scene.get_path ()).stem ().string ();
        }

        /// The cube of the engine with the tints of Reef, for the window and the task bar.
        std::vector< std::uint8_t > make_icon (int side)
        {
            constexpr int samples = 4;                      // of each side of a pixel, for soft edges

            const Theme &   reef = get_themes ().front ();
            const Tint      tints[3] { Tint::yellow, Tint::pink, Tint::teal };
            const glm::vec2 faces[3][4]
            {
                { { 0.50f, 0.02f }, { 0.93f, 0.26f }, { 0.50f, 0.50f }, { 0.07f, 0.26f } },
                { { 0.07f, 0.26f }, { 0.50f, 0.50f }, { 0.50f, 0.98f }, { 0.07f, 0.74f } },
                { { 0.93f, 0.26f }, { 0.93f, 0.74f }, { 0.50f, 0.98f }, { 0.50f, 0.50f } },
            };

            // Inside a face whose corners go round as the hands of a clock.
            const auto inside = [] (const glm::vec2 (& face)[4], const glm::vec2 & point)
            {
                for (int i = 0; i < 4; ++i)
                {
                    const glm::vec2 edge = face[(i + 1) % 4] - face[i], to = point - face[i];
                    if (edge.x * to.y - edge.y * to.x < 0.f) return false;
                }

                return true;
            };

            std::vector< std::uint8_t > pixels (std::size_t(side * side * 4));

            for (int y = 0; y < side; ++y)
            {
                for (int x = 0; x < side; ++x)
                {
                    glm::vec3 sum (0.f);
                    int       covered = 0;

                    for (int i = 0; i < samples * samples; ++i)
                    {
                        const glm::vec2 point = (glm::vec2(float(x), float(y)) + glm::vec2(float(i % samples) + 0.5f, float(i / samples) + 0.5f) / float(samples)) / float(side);

                        for (int face = 0; face < 3; ++face)
                        {
                            if (!inside (faces[face], point)) continue;

                            sum += reef.get (tints[face]);
                            ++covered;
                            break;
                        }
                    }

                    std::uint8_t * const pixel = &pixels[std::size_t((y * side + x) * 4)];

                    for (int channel = 0; channel < 3; ++channel) pixel[channel] = std::uint8_t(covered ? sum[channel] / float(covered) * 255.f + 0.5f : 0.f);

                    pixel[3] = std::uint8_t(covered * 255 / (samples * samples));
                }
            }

            return pixels;
        }

        /// A screen where the main window is not; nullptr with one screen.
        const ImGuiPlatformMonitor * find_other_monitor ()
        {
            const ImGuiViewport        & main     = *ImGui::GetMainViewport ();
            const ImGuiPlatformMonitor * const found = ImGui::GetViewportPlatformMonitor (const_cast< ImGuiViewport * >(&main));

            for (const ImGuiPlatformMonitor & monitor : ImGui::GetPlatformIO ().Monitors)
            {
                if (monitor.MainPos.x != found->MainPos.x || monitor.MainPos.y != found->MainPos.y) return &monitor;
            }

            return nullptr;
        }

        void open_dialog (const char * name)
        {
            ImGui::OpenPopup        (name);
            ImGui::SetNextWindowPos (ImGui::GetMainViewport ()->GetCenter (), ImGuiCond_Always, { 0.5f, 0.5f });
        }

    }

    const char * Workspace::to_text (Panel  panel)  { return panels [std::size_t(panel) ].name; }
    const char * Workspace::to_text (Layout layout) { return layouts[std::size_t(layout)].name; }
    Icon         Workspace::icon_of (Panel  panel)  { return panels [std::size_t(panel) ].icon; }
    Tint         Workspace::tint_of (Panel  panel)  { return panels [std::size_t(panel) ].tint; }

    Workspace::Workspace (const Editor_Services & given_services) : services (given_services)
    {
        open.fill (true);
        open[std::size_t(Panel::material)]  = false;        // only when a material is edited
        open[std::size_t(Panel::animation)] = false;
    }

    Workspace::~Workspace ()
    {
        ui::set_paints (nullptr);
        flush_preferences ();
    }

    // ------------------------------------------------------------------------
    // Called by Debug_UI_System

    void Workspace::initialize ()
    {
        thumbnails     = std::make_unique< Thumbnails     >(services.resources);
        paints         = std::make_unique< Paints         >();

        ui::set_paints (paints.get ());

        scene_view     = std::make_unique< Scene_View     >(services, *this);
        hierarchy_view = std::make_unique< Hierarchy_View >(services);
        world_view     = std::make_unique< World_View     >(services);
        stats_view     = std::make_unique< Stats_View     >(services);
        asset_browser  = std::make_unique< Asset_Browser  >(services, *this, *thumbnails);
        inspector_view = std::make_unique< Inspector_View >(services, *asset_browser, *thumbnails, [this] (const std::string & file, int line)
        {
            edit_code (services.resources.get_root () + file, line);
        });
        console_view   = std::make_unique< Console_View   >(services.console, services.log, [this] (const Code_Place & place)
        {
            edit_code (services.resources.get_root () + place.file, place.line);
        },
        [this] { return services.cs.get_status (); });
        profiler_view  = std::make_unique< Profiler_View  >();
        project_view   = std::make_unique< Project_View   >(services, *this);
        palette        = std::make_unique< Palette_View   >(services, *this);
        material_view  = std::make_unique< Material_View  >(services, *this, *thumbnails);
        animation_view = std::make_unique< Animation_View >(services, *this, *thumbnails);
        first_steps_view = std::make_unique< First_Steps_View >(services, *this);
        script_help_view = std::make_unique< Script_Help_View >();

        floating = std::make_unique< Floating_Windows >();

        add_settings ();

        // An exported game has no editor to ask anything to.
        if (!services.debug_ui.is_locked ())
        {
            add_actions     ();
            load_user_files ();

            // Not of the game that is exported: it is the icon of the editor.
            services.window.set_icon (make_icon (64).data (), 64);
        }

        if (shows_first_steps) first_steps_view->open ();

        if (files)  notices          = std::make_unique< Notices >();
        if (themes) preferences_view = std::make_unique< Preferences_View >(services, *this, *themes);

        // Now, and not in the first frame, which would have the colours of another theme.
        // A file without Screen= was saved at 100 %.
        if (const char * file = ImGui::GetIO ().IniFilename)
        {
            std::ifstream stream (file, std::ios::binary);

            if (stream) floating->load (std::string(std::istreambuf_iterator< char >(stream), {}));
        }

        reads_old_look = false;

        ui::load_fonts ();
    }

    void Workspace::run_commands () { services.console.run_pending (); }

    void Workspace::begin_frame ()
    {
        apply_layout_files ();                  // first: a loaded one may be of another scale

        const float now = services.window.get_screen_scale ();

        if (!style_changed && now == screen_scale) return;

        // Another monitor, or a layout saved with another scale.
        if (now != screen_scale) ui::rescale_docks (now / screen_scale);

        screen_scale  = now;
        style_changed = false;
        apply_style ();
    }

    void Workspace::apply_style ()
    {
        ui::Style_Options options;

        options.scale        = preferences.scale;
        options.corners      = preferences.corners;
        options.spacing      = preferences.spacing;
        options.less_motion  = preferences.less_motion;
        options.screen_scale = screen_scale;

        ui::set_style (preview ? *preview : themes ? themes->find (preferences.theme) : get_themes ().front (), options);
    }

    void Workspace::draw (float delta_time)
    {
        ui::update_pulses       (delta_time);
        stats_view->add_frame   (delta_time);
        thumbnails->begin_frame ();
        paints    ->begin_frame ();

        const bool is_playing = services.editor.is_playing ();

        if (is_playing && !was_playing) focus (Panel::scene);               // the keys are for the game
        was_playing = is_playing;

        // From the edges to the middle: what is left is for the windows.

        draw_menus      ();
        draw_toolbar    ();
        draw_status_bar ();

        const ImGuiID dock = ImHashStr ("editor dock");

        if (!layout_checked)
        {
            // The first time there is no editor.ini.
            const ImGuiDockNode * node = ImGui::DockBuilderGetNode (dock);
            if (next_layout < 0 && (!node || !node->IsSplitNode ())) next_layout = int(Layout::classic);
            layout_checked = true;
        }

        console_seen = false;

        if (next_layout >= 0) build_layout   (dock, Layout(std::exchange (next_layout, -1)));
        if (next_detach >= 0) build_detached (Panel(std::exchange (next_detach, -1)));

        // Around the scene everything is calm: the lines between the windows are as what is behind them.
        ImGui::PushStyleColor        (ImGuiCol_Separator, ui::color (ui::theme ().deep));
        ImGui::PushStyleColor        (ImGuiCol_Border,    ui::color (ui::theme ().deep));
        ImGui::DockSpaceOverViewport (dock, ImGui::GetMainViewport (), ImGuiDockNodeFlags_NoCloseButton);         // each tab has its own
        ImGui::PopStyleColor         (2);

        const auto shown = [this] (Panel panel) -> bool & { return open[std::size_t(panel)]; };

        for (std::size_t i = 0; i < panel_count; ++i)
        {
            if (!open[i]) continue;

            const Panel panel = Panel(i);

            if (panel_to_focus == int(i)) { ImGui::SetNextWindowFocus (); panel_to_focus = -1; }

            ImGui::SetNextWindowSize ({ ui::em () * 26.f, ui::em () * 30.f }, ImGuiCond_FirstUseEver);

            const Profile_Scope scope (panels[i].name);

            switch (panel)
            {
                case Panel::scene:     scene_view    ->draw (shown (panel), delta_time); break;
                case Panel::hierarchy: hierarchy_view->draw (shown (panel)); break;
                case Panel::inspector: inspector_view->draw (shown (panel)); break;
                case Panel::world:     world_view    ->draw (shown (panel)); break;
                case Panel::assets:    asset_browser ->draw (shown (panel)); break;
                case Panel::stats:     stats_view    ->draw (shown (panel)); break;
                case Panel::project:   project_view  ->draw (shown (panel)); break;
                case Panel::material:  material_view ->draw (shown (panel)); break;
                case Panel::animation: animation_view->draw (shown (panel)); break;

                case Panel::console:
                    if (ui::begin_panel (panels[i].name, panels[i].icon, panels[i].tint, &open[i]))
                    {
                        console_view->draw (std::exchange (just_opened, false));
                        console_seen = true;                // not only open: it may be behind another tab
                    }
                    console_focused = ImGui::IsWindowFocused (ImGuiFocusedFlags_RootAndChildWindows);
                    ui::end_panel ();
                    break;

                case Panel::profiler:
                    if (ui::begin_panel (panels[i].name, panels[i].icon, panels[i].tint, &open[i])) profiler_view->draw ();
                    ui::end_panel ();
                    break;

                case Panel::count: break;
            }
        }

        draw_tab_menu ();
        floating->update ();

        if (!is_open (Panel::scene))
        {
            services.debug_ui .set_area      ({});
            services.ui_system.set_safe_area ({});
        }

        draw_dialogs ();
        draw_project_dialogs ();
        material_view->draw_dialogs ();
        watch_first_steps ();
        first_steps_view->draw ();
        draw_keys    ();
        draw_about   ();
        script_help_view->draw ();
        write_script_support_once ();
        if (preferences_view) preferences_view->draw ();
        if (notices && notices->draw (ui::has_less_motion ())) focus (Panel::console);

        palette->draw ();
    }

    void Workspace::draw_last_image () { scene_view->draw_over_screen (); }
    void Workspace::prepare_scene   () { scene_view->prepare (); }
    void Workspace::end_frame ()
    {
        if (std::exchange (takes_picture, false))
        {
            scene_view->save_picture (".genesis/picture.bmp");
            services.render_system.set_clean (false);

            if (const auto then = std::exchange (after_picture, nullptr)) then ();
        }

        // This image already had the handles: the next one is drawn without them.
        if (services.editor.take_picture_request ())
        {
            takes_picture = true;
            services.render_system.set_clean (true);
        }

        scene_view->apply_size ();
    }

    void Workspace::draw_quick_console ()
    {
        was_playing = services.editor.is_playing ();

        if (!quick_console) return;

        const ImGuiViewport & screen = *ImGui::GetMainViewport ();

        ImGui::SetNextWindowPos      (screen.Pos);
        ImGui::SetNextWindowSize     ({ screen.Size.x, screen.Size.y * 0.42f });
        ImGui::SetNextWindowViewport (screen.ID);
        ImGui::SetNextWindowBgAlpha  (0.92f);

        if (ImGui::Begin ("Quick console", nullptr, bar_flags)) console_view->draw (std::exchange (just_opened, false));

        const ImVec2 corner = ImGui::GetWindowPos (), size = ImGui::GetWindowSize ();
        const float  line   = ui::em () * 0.2f;

        ui::draw_gradient (*ImGui::GetWindowDrawList (), { corner.x, corner.y + size.y - line }, { corner.x + size.x, corner.y + size.y });

        ImGui::End ();
    }

    void Workspace::draw_play_control ()
    {
        Editor & editor = services.editor;

        // Never in a finished game, nor in one that was started to play it.
        if (!seen_editing || services.debug_ui.is_locked () || services.debug_ui.is_visible () || editor.get_mode () == Editor::Mode::editing) return;

        const ImGuiViewport & screen = *ImGui::GetMainViewport ();

        const float em       = ui::em (), side = std::floor (em * 1.9f);
        const bool  captured = services.input.is_mouse_hidden ();
        const bool  paused   = editor.get_mode () == Editor::Mode::paused;
        const float under    = quick_console ? screen.Size.y * 0.42f : 0.f;

        // In the top right corner, where it is less likely to cover the interface of the game; moved by
        // what it was dragged, and never out of the window.
        const float right = screen.Size.x - em * 0.5f;
        const float x     = std::clamp (right + control_moved.x, em * 12.f, std::max (screen.Size.x, em * 12.f));
        const float y = std::clamp (em * 0.5f + under + control_moved.y, 0.f, std::max (screen.Size.y - side * 2.f, 0.f));

        ImGui::SetNextWindowPos      ({ screen.Pos.x + x, screen.Pos.y + y }, ImGuiCond_Always, { 1.f, 0.f });
        ImGui::SetNextWindowViewport (screen.ID);

        // It lets the game be seen while the mouse cannot reach it.
        ImGui::PushStyleVar (ImGuiStyleVar_Alpha,          captured ? 0.5f : 1.f);
        ImGui::PushStyleVar (ImGuiStyleVar_WindowPadding,  { em * 0.35f, em * 0.35f });
        ImGui::PushStyleVar (ImGuiStyleVar_WindowRounding, em * 0.6f);
        ImGui::PushStyleVar (ImGuiStyleVar_ItemSpacing,    { em * 0.25f, 0.f });

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking
                                     | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;

        if (ImGui::Begin ("##play control", nullptr, flags))
        {
            // The grip, to take it somewhere else.

            const ImVec2 grip = ImGui::GetCursorScreenPos ();
            ImGui::InvisibleButton ("grip", { em * 0.8f, side });

            if (ImGui::IsItemActive ())
            {
                control_moved.x = x - right + ImGui::GetIO ().MouseDelta.x;
                control_moved.y = y - em * 0.5f - under    + ImGui::GetIO ().MouseDelta.y;
            }

            const ImU32 dots = ui::color (ui::theme ().dim, ImGui::IsItemHovered () ? 1.f : 0.6f);

            for (int i = 0; i < 6; ++i) ImGui::GetWindowDrawList ()->AddCircleFilled ({ grip.x + em * (i % 2 ? 0.55f : 0.25f), grip.y + side * 0.5f + float(i / 2 - 1) * em * 0.35f }, em * 0.08f, dots);

            const auto help = [&] (const char * action, const char * text) { return services.actions.get_help (action, text); };

            ImGui::SameLine ();
            if (ui::icon_button ("stop", Icon::stop, Tint::red, help ("game.play", "Stop and bring the scene back").c_str (), false, side)) services.actions.run ("game.play");

            ImGui::SameLine ();
            if (ui::icon_button ("pause", paused ? Icon::play : Icon::pause, paused ? Tint::green : Tint::yellow, help ("game.pause", paused ? "Continue" : "Pause").c_str (), paused, side))
            {
                services.actions.run ("game.pause");
            }

            ImGui::SameLine ();
            ImGui::BeginDisabled (!paused);
            if (ui::icon_button ("step", Icon::step, Tint::yellow, help ("game.step", "One frame").c_str (), false, side)) services.actions.run ("game.step");
            ImGui::EndDisabled ();

            ImGui::SameLine ();
            if (ui::icon_button ("tools", Icon::layout, Tint::teal, help ("view.full", "Show the tools").c_str (), false, side)) services.actions.run ("view.full");

            if (captured)
            {
                ImGui::SameLine ();
                ImGui::SetCursorPosY (ImGui::GetCursorPosY () + (side - ImGui::GetTextLineHeight ()) * 0.5f);
                ImGui::TextDisabled ("Esc: mouse");
            }

            const ImVec2 corner = ImGui::GetWindowPos (), size = ImGui::GetWindowSize ();

            ui::draw_gradient (*ImGui::GetWindowDrawList (), { corner.x + em * 0.6f, corner.y + size.y - ui::px (3.f) }, { corner.x + size.x - em * 0.6f, corner.y + size.y - ui::px (1.f) });
        }

        ImGui::End ();
        ImGui::PopStyleVar (4);
    }

    // ------------------------------------------------------------------------
    // Actions

    void Workspace::toggle_console ()
    {
        if (!services.debug_ui.is_visible ())
        {
            quick_console = !quick_console;
            just_opened   = quick_console;
            if (quick_console) services.editor.free_mouse ();
            return;
        }

        if (is_open (Panel::console) && console_focused) { set_open (Panel::console, false); focus (Panel::scene); return; }

        focus (Panel::console);
        just_opened = true;
    }

    void Workspace::set_open (Panel panel, bool value)
    {
        open[std::size_t(panel)] = value;
        if (panel == Panel::console && !value) console_focused = false;
        ImGui::MarkIniSettingsDirty ();
    }

    void Workspace::toggle_panel (Panel panel)
    {
        if (is_open (panel)) set_open (panel, false);
        else                 focus    (panel);
    }

    void Workspace::focus (Panel panel)
    {
        if (!is_open (panel)) set_open (panel, true);
        panel_to_focus = int(panel);
    }

    void Workspace::set_theme (const std::string & name)
    {
        preferences.theme = name;
        preview.reset ();
        complete_step (First_Step::theme);
        change_preferences ();
    }

    void Workspace::set_scale (float value)
    {
        preferences.scale = std::clamp (value, 0.7f, 2.f);
        change_preferences ();
    }

    // ------------------------------------------------------------------------
    // Layouts of the user

    void Workspace::save_layout (const std::string & name)
    {
        if (files && !name.empty ()) layout_to_save = to_file_name (name);
    }

    void Workspace::load_layout (const std::string & name)
    {
        if (!files) return;

        const auto text = files->read ("layouts/" + name + ".ini");

        const std::string wrong = text ? find_layout_problem (*text) : "the file is not there";

        if (!wrong.empty ()) { log_warning ("Layouts: %s cannot be loaded: %s", name.c_str (), wrong.c_str ()); return; }

        next_layout_text = *text;
    }

    void Workspace::remove_layout (const std::string & name)
    {
        if (!files || !files->remove ("layouts/" + name + ".ini")) return;

        list_layouts ();
    }

    void Workspace::apply_layout_files ()
    {
        // Between two frames: ImGui cannot read or write its windows in the middle of one.

        if (!layout_to_save.empty ())
        {
            const std::string name = std::exchange (layout_to_save, {});
            std::size_t       size = 0;
            const char *      text = ImGui::SaveIniSettingsToMemory (&size);

            if (files->write ("layouts/" + name + ".ini", { text, size })) log_info ("Layouts: %s saved", name.c_str ());

            ImGui::MarkIniSettingsDirty ();                 // saving cancels the one of editor.ini that was waiting
            list_layouts ();
        }

        if (!next_layout_text.empty ())
        {
            const std::string text = std::exchange (next_layout_text, {});

            // A panel that the file does not know would be left floating.
            open.fill (false);
            screen_scale    = 1.f;                          // of a file that does not say it
            console_focused = false;
            panel_to_focus  = -1;
            next_layout     = -1;
            layout_checked  = true;
            style_changed   = true;

            floating->clear ();
            floating->load  (text);
            ImGui::MarkIniSettingsDirty ();
        }
    }

    void Workspace::list_layouts ()
    {
        own_layouts.clear ();

        for (const std::string & file : files->list ("layouts", ".ini")) own_layouts.push_back (file.substr (0, file.size () - 4));

        refresh_own_actions ();
    }

    void Workspace::open_preferences (int page)
    {
        if (preferences_view) preferences_view->open (Preferences_View::Page(page));
    }

    void Workspace::themes_changed ()
    {
        style_changed = true;
        refresh_own_actions ();
    }

    void Workspace::notify (Icon icon, Tint tint, std::string text, std::function< void () > on_click)
    {
        if (notices) notices->add (icon, tint, std::move(text), std::move(on_click));
    }

    void Workspace::notify_saved ()
    {
        if (services.editor.has_unsaved_changes ()) return;

        notify        (Icon::save, Tint::green, scene_name (services.scene) + " saved");
        complete_step (First_Step::save);
    }

    void Workspace::complete_step (First_Step step)
    {
        First_Steps steps (preferences.first_steps);

        if (!steps.complete (step)) return;

        change_preferences ();
        ui::pulse (ui::pulse_id (get_info (step).id));

        if (steps.count_done () == std::size_t(First_Step::count)) notify (Icon::star, Tint::yellow, "All the first steps are done. The editor is yours.");
    }

    void Workspace::watch_first_steps ()
    {
        Editor & editor = services.editor;

        if (editor.is_flying ())                      complete_step (First_Step::look_around);
        if (editor.get_gizmo ().is_dragging ())       complete_step (First_Step::move_object);
        if (editor.get_folders_made () > 0)           complete_step (First_Step::folder);

        seen_editing |= editor.get_mode () == Editor::Mode::editing;

        if (seen_editing && editor.get_mode () == Editor::Mode::playing) complete_step (First_Step::play);
    }

    void Workspace::read_log (bool tools_visible)
    {
        const std::uint64_t now = services.log.get_version ();

        if (now == log_version) return;

        const auto          entries = services.log.get_entries ();
        const std::uint64_t seen    = std::exchange (log_version, now);

        const auto first_line = [] (const std::string & text) { return text.substr (0, text.find ('\n')); };

        last_message.clear ();
        if (!entries.empty ()) { last_message = first_line (entries.back ().text); last_level = int(entries.back ().level); }

        // What goes wrong while the console is not on the screen comes to the corner. With the tools
        // hidden it is only counted as read, or showing them would bring a flood of old ones.

        if (!tools_visible || console_seen || quick_console) return;

        for (const Log_History::Entry & entry : entries)
        {
            if (entry.version <= seen) continue;

            if      (entry.level == Log_History::Level::error)   notify (Icon::error,   Tint::red,    first_line (entry.text));
            else if (entry.level == Log_History::Level::warning) notify (Icon::warning, Tint::yellow, first_line (entry.text));
        }
    }

    void Workspace::preview_theme (std::optional< Theme > theme)
    {
        preview       = std::move(theme);
        style_changed = true;
    }

    // ------------------------------------------------------------------------
    // Files of the user

    void Workspace::load_user_files ()
    {
        files = std::make_unique< User_Files >(platform::get_user_folder ());

        if (const auto text = files->read ("keys.json"))
        {
            try                                     { services.actions.from_text (*text); }
            catch (const std::exception & exception) { log_warning ("Keys: %s", exception.what ()); }
        }

        themes = std::make_unique< Theme_Library >(*files);
        themes->load ();
        list_layouts ();

        const auto stored = files->read ("preferences.json");

        // Before, the theme and the size were in the editor.ini of each project.
        reads_old_look = !stored;

        if (const auto & text = stored)
        {
            try                                     { preferences = Preferences::from_text (*text); }
            catch (const std::exception & exception) { log_warning ("Preferences: %s", exception.what ()); }
        }

        std::error_code error;

        if (!records_recent || !std::filesystem::exists (Project::file_name, error)) return;

        // By itself only once. It is marked when it opens, not when it closes.
        if (!preferences.saw_first_steps)
        {
            preferences.saw_first_steps = true;
            shows_first_steps           = true;
            change_preferences ();
        }

        const std::string here = platform::to_utf8 (std::filesystem::current_path (error));

        if (error || (!preferences.recent_projects.empty () && preferences.recent_projects.front () == here)) return;

        put_first (preferences.recent_projects, here, Preferences::most_projects);
        change_preferences ();
    }

    void Workspace::change_preferences ()
    {
        preferences_changed = true;
        style_changed       = true;
        save_timer          = 1.f;
    }

    void Workspace::flush_preferences ()
    {
        if (!files) return;

        save_timer = 0.f;

        if (services.actions.take_changed () || keys_changed)
        {
            keys_changed = false;
            files->write ("keys.json", services.actions.to_text ());
        }

        if (preferences_changed)
        {
            preferences_changed = false;
            files->write ("preferences.json", preferences.to_text ());
        }
    }

    void Workspace::show_asset (const Asset & asset)
    {
        asset_browser->select (asset);
        focus (Panel::inspector);
    }

    void Workspace::use_asset (const Asset & asset)
    {
        switch (asset.type)
        {
            case Asset_Type::scene:
            case Asset_Type::sound:
            case Asset_Type::prefab:
            case Asset_Type::model:
            case Asset_Type::texture:
            case Asset_Type::material:
            case Asset_Type::shader:
            case Asset_Type::script:   asset_browser->activate (asset); break;
            default:                  show_asset (asset);             break;
        }
    }

    void Workspace::edit_code (const std::string & file, int line)
    {
        const std::filesystem::path path = platform::from_utf8 (file);
        std::error_code             error;

        // The folder of the project is the one above the assets, which are given relative to it: "assets/".
        const std::filesystem::path project = std::filesystem::absolute (platform::from_utf8 (services.resources.get_root ()), error).parent_path ().parent_path ();

        if (!std::filesystem::exists (path, error)) { log_warning ("Editor: there is no %s", file.c_str ()); return; }

        if (!platform::open_code (preferences.code_editor, path, line, project))
        {
            log_error ("Editor: the code editor could not start. Choose a program (.exe) in Preferences > Code editor");
        }
    }

    void Workspace::show_material        (const std::string & name)         { material_view->show (name); }
    void Workspace::show_animation       (const std::string & path)         { animation_view->show (path); }
    void Workspace::ask_material_removal (std::vector< std::string > names) { material_view->ask_removal (std::move(names)); }

    void Workspace::open_scene (const std::string & path) { protect_changes ("open another scene", [this, path] { services.editor.open (path); }); }
    void Workspace::new_scene  ()                         { protect_changes ("start a new scene",  [this]       { services.editor.create_scene (); }); }
    void Workspace::quit       ()                         { protect_changes ("close the editor",   [this]       { services.kernel.stop (); }); }

    void Workspace::drop_files (std::vector< std::string > paths, const glm::vec2 & point)
    {
        if (!asset_browser || paths.empty ()) return;

        asset_browser->drop_files (std::move(paths), point);
        focus (Panel::assets);
    }

    void Workspace::open_project ()
    {
        if (const auto folder = platform::pick_folder ("Open a project")) change_project (platform::to_utf8 (*folder));
    }

    void Workspace::open_project (const std::string & folder) { change_project (folder); }

    const std::vector< Workspace::Recent_Project > & Workspace::read_recent (bool again)
    {
        const std::vector< std::string > & recent = preferences.recent_projects;

        // A folder of the network would stop every frame.
        if (!again && recent_read.size () == recent.size ()) return recent_read;

        std::error_code   error;
        const std::string here = platform::to_utf8 (std::filesystem::current_path (error));

        recent_read.clear ();

        for (const std::string & folder : recent)
        {
            const std::filesystem::path path = platform::from_utf8 (folder);

            recent_read.push_back ({ folder, platform::to_utf8 (path.filename ()), platform::to_utf8 (path.parent_path ()),
                                     std::filesystem::exists (path / Project::file_name, error), folder == here });
        }

        return recent_read;
    }

    void Workspace::draw_recent_menu ()
    {
        if (!ui::begin_menu (Icon::project, Tint::violet, "Open recent", !preferences.recent_projects.empty ())) return;

        const std::vector< Recent_Project > & recent = read_recent (ImGui::IsWindowAppearing ());

        std::string chosen;

        for (std::size_t i = 0; i < recent.size (); ++i)
        {
            const Recent_Project & project = recent[i];

            ImGui::PushID (int(i));

            if (ui::menu_item (Icon::project, Tint(i % tint_count), project.name.c_str (), project.exists ? project.where.c_str () : "not there now",
                               project.is_here, project.exists && !project.is_here))
            {
                chosen = project.folder;
            }

            ImGui::PopID ();
        }

        ImGui::Separator ();

        if (ui::menu_item (Icon::trash, Tint::red, "Clear the list"))
        {
            preferences.recent_projects.clear ();
            change_preferences ();
        }

        ImGui::EndMenu ();

        if (!chosen.empty ()) open_project (chosen);
    }

    void Workspace::new_project ()
    {
        asks_project = true;
        new_name[0]  = 0;

        new_templates = list_templates (get_engine_assets ().parent_path ());
        new_template  = 0;
        new_pictures.clear ();

        for (const Project_Template & each : new_templates)
        {
            std::shared_ptr< Texture > picture;

            if (!each.picture.empty ())
            {
                // Read by hand: the folder of the engine can have any letters.
                std::ifstream in (each.picture, std::ios::binary);
                const std::vector< std::uint8_t > bytes { std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >() };

                try { picture = std::make_shared< Texture > (Image::from_memory (bytes.data (), bytes.size (), each.id), Texture_Use::surface); }
                catch (const std::exception & exception) { log_warning ("Editor: %s", exception.what ()); }
            }

            new_pictures.push_back (std::move(picture));
        }
    }

    void Workspace::open_launcher ()
    {
        std::string path;

        if (const auto kept = User_Files(platform::get_user_folder ()).read ("launcher.json")) path = launcher::Launcher_Settings::from_text (*kept).path;

        const std::filesystem::path program = platform::from_utf8 (path);
        std::error_code             error;

        if (program.is_absolute () && program.extension () == ".exe" && std::filesystem::is_regular_file (program, error)
            && platform::launch (program, {}, program.parent_path ())) return;

        platform::open_page ("https://github.com/miguelrg14/Genesis-Engine/releases");
    }

    void Workspace::draw_templates ()
    {
        ImDrawList &  list  = *ImGui::GetWindowDrawList ();
        const auto &  theme = ui::theme ();
        const float   em    = ui::em ();
        const float   wide  = em * 12.f, picture_high = wide * 0.5625f, high = picture_high + em * 4.6f, round = em * 0.7f;
        const ImVec2  from  = ImGui::GetCursorScreenPos ();

        for (int i = 0; i < int(new_templates.size ()); ++i)
        {
            const Project_Template & each = new_templates[std::size_t(i)];

            const bool   on = new_template == i;
            const ImVec2 a (from.x + float(i % 3) * (wide + em * 0.7f), from.y + float(i / 3) * (high + em * 0.7f)), b (a.x + wide, a.y + high), end (b.x, a.y + picture_high);

            ImGui::PushID (i);
            ImGui::SetCursorScreenPos (a);

            if (ImGui::InvisibleButton ("template", { wide, high }, ImGuiButtonFlags_EnableNav)) new_template = i;

            const bool hovered = ImGui::IsItemHovered () || (ImGui::IsItemFocused () && ImGui::GetIO ().NavVisible);

            list.AddRectFilled (a, b, ui::color (on ? chosen_ground (theme, Tint::green) : theme.raised), round);

            if (const auto & picture = new_pictures[std::size_t(i)])
            {
                list.AddImageRounded (ImTextureRef(ImTextureID(picture->get_id ())), a, end, { 0.f, 0.f }, { 1.f, 1.f }, IM_COL32_WHITE, round, ImDrawFlags_RoundCornersTop);
            }
            else
            {
                list.AddRectFilled (a, end, ui::color (mix_colors (theme.deep, theme.accent, 0.3f)), round, ImDrawFlags_RoundCornersTop);
                ui::draw_icon (list, Icon::plus, { a.x + (wide - em * 3.f) * 0.5f, a.y + (picture_high - em * 3.f) * 0.5f }, em * 3.f, ui::color (Tint::green));
            }

            list.AddText (ui::bold (), ImGui::GetFontSize (), { a.x + em * 0.7f, end.y + em * 0.5f }, ui::color (theme.text), each.name.c_str ());
            list.AddText (ImGui::GetFont (), ImGui::GetFontSize () * 0.9f, { a.x + em * 0.7f, end.y + em * 1.9f }, ui::color (on ? mix_colors (theme.dim, theme.text, 0.5f) : theme.dim),
                          each.text.c_str (), nullptr, wide - em * 1.4f);

            if (on || hovered) list.AddRect (a, b, ui::color (theme.accent, on ? 1.f : 0.5f), round, ui::px (2.f));

            ImGui::PopID ();
        }

        const int rows = (int(new_templates.size ()) + 2) / 3;

        ImGui::SetCursorScreenPos (from);
        ImGui::Dummy ({ wide * 3.f + em * 1.4f, float(rows) * high + float(rows - 1) * em * 0.7f });
    }

    void Workspace::change_project (const std::string & folder)
    {
        if (!std::filesystem::exists (platform::from_utf8 (folder) / Project::file_name))
        {
            problem = "There is no project in " + folder;
            return;
        }

        protect_changes ("open another project", [this, folder]
        {
            flush_preferences ();           // the new one reads them while this one is still alive

            if (platform::launch (platform::get_executable (), { "--project", folder }, platform::from_utf8 (folder))) services.kernel.stop ();
            else problem = "The project could not be opened";
        });
    }

    void Workspace::build_game ()
    {
        protect_changes ("build the game", [this]
        {
            const auto parent = platform::pick_folder ("Folder for the game");
            if (!parent) return;

            const std::filesystem::path folder = *parent / platform::from_utf8 (to_file_name (services.project.name));

            try
            {
                export_project (services.project, std::filesystem::current_path (), platform::get_executable (), folder);

                log_info ("Project: the game is in %s", platform::to_utf8 (folder).c_str ());
                notify   (Icon::play, Tint::green, "The game is ready. Click to see its folder", [folder] { platform::show_folder (folder); });
            }
            catch (const std::exception & exception)
            {
                problem = exception.what ();
                log_error ("%s", exception.what ());
            }
        });
    }

    void Workspace::protect_changes (const std::string & action, std::function< void () > then)
    {
        if (!services.editor.has_unsaved_changes ()) { then (); return; }

        // The question needs the editor, and what is saved is the scene as it was before playing.
        services.debug_ui.set_visible (true);
        if (services.editor.get_mode () != Editor::Mode::editing) services.editor.stop ();

        waiting     = std::move(then);
        waiting_for = action;
    }

    void Workspace::save (std::function< void () > then)
    {
        if (services.scene.get_path ().empty ())
        {
            asks_name    = true;
            new_name[0]  = 0;
            after_saving = std::move(then);
            return;
        }

        services.editor.save ();
        notify_saved ();

        if (!services.editor.has_unsaved_changes ()) after_picture = std::move(then);
    }

    // ------------------------------------------------------------------------
    // Bars

    void Workspace::draw_menus ()
    {
        const ImGuiStyle & style = ImGui::GetStyle ();

        ImGui::PushStyleVar (ImGuiStyleVar_FramePadding, { style.FramePadding.x, style.FramePadding.y * 1.3f });

        const bool visible = ImGui::BeginMainMenuBar ();

        ImGui::PopStyleVar ();

        if (!visible) return;

        const ImVec2 corner = ImGui::GetWindowPos (), size = ImGui::GetWindowSize ();
        ImDrawList & list   = *ImGui::GetWindowDrawList ();
        const float  em     = ui::em ();

        // The paint, and glass under what is written on it. The glass of the menus is as wide as they
        // turn out to be, so it is drawn after them and under them.
        ImDrawListSplitter layers;

        layers.Split             (&list, 2);
        layers.SetCurrentChannel (&list, 0);

        ui::draw_paint (list, corner, { corner.x + size.x, corner.y + size.y }, ui::theme (), 0.42f);

        layers.SetCurrentChannel (&list, 1);

        const float inset = std::floor (size.y * 0.12f), round = ImGui::GetStyle ().FrameRounding;

        const auto glass = [&] (float from, float to)
        {
            layers.SetCurrentChannel (&list, 0);
            ui::draw_glass           (list, { from, corner.y + inset }, { to, corner.y + size.y - inset }, round);
            layers.SetCurrentChannel (&list, 1);
        };

        const auto menu = [] (const char * name) { return ImGui::BeginMenu (name); };

        ui::draw_logo (list, { corner.x + em * 0.6f, corner.y + (size.y - em * 1.25f) * 0.5f }, em * 1.25f);
        ImGui::Dummy  ({ em * 1.6f, 0.f });

        Editor & editor = services.editor;

        if (menu ("File"))
        {
            item ("file.new_scene");

            if (ui::begin_menu (Icon::scene, Tint::orange, "Open scene"))
            {
                for (const Asset & asset : list_assets (services.resources.get_root ()))
                {
                    if (asset.type == Asset_Type::scene && ui::menu_item (Icon::scene, Tint::orange, asset.get_name ().c_str (), nullptr, asset.path == services.scene.get_path ())) open_scene (asset.path);
                }

                ImGui::EndMenu ();
            }

            ImGui::Separator ();
            item ("file.save");
            item ("file.save_as", "Save as...");
            ImGui::Separator ();
            item ("file.new_project");
            item ("file.open_project");
            draw_recent_menu ();
            item ("file.launcher");
            if (ui::menu_item (Icon::project, Tint::orange, "Project settings")) focus (Panel::project);
            item ("file.build");
            ImGui::Separator ();
            item ("file.quit", nullptr, "Alt+F4");              // of Windows: it cannot be changed
            ImGui::EndMenu ();
        }

        if (menu ("Edit"))
        {
            item ("edit.undo");
            item ("edit.redo");
            ImGui::Separator ();
            item ("edit.cut");
            item ("edit.copy");
            item ("edit.paste");
            item ("edit.duplicate");
            item ("edit.group");
            item ("edit.focus", "Look at it");
            item ("edit.select_all");
            item ("edit.delete");
            ImGui::Separator ();
            item ("view.preferences", "Preferences...");
            ImGui::EndMenu ();
        }

        if (menu ("Create")) { draw_create_menu (services); ImGui::EndMenu (); }

        if (menu ("Window"))
        {
            for (std::size_t i = 0; i < panel_count; ++i)
            {
                const Panel panel = Panel(i);

                // The key of the console is taken by the window of the program, before the editor sees it.
                const char * const system_keys = panel == Panel::console ? "Key left of 1" : nullptr;

                if (ui::menu_item (panels[i].icon, panels[i].tint, panels[i].name, system_keys, open[i])) toggle_panel (panel);
            }

            ImGui::Separator ();

            // It hides the tools and plays; the key of the other action brings them back.
            const std::string back = services.actions.get_keys ("view.full");

            item ("game.play_full", nullptr, back.empty () ? nullptr : back.c_str ());

            const std::string move = std::string("Move ") + panels[last_panel].name + " to a new window";

            item ("window.detach", move.c_str ());
            ImGui::EndMenu ();
        }

        if (menu ("Layout")) { draw_layout_menu (); ImGui::EndMenu (); }
        if (menu ("Theme"))  { draw_theme_menu  (); ImGui::EndMenu (); }

        if (menu ("Help"))
        {
            item ("view.first_steps");
            item ("view.palette");
            item ("view.keys");
            item ("view.script_help");
            item ("view.about");
            ImGui::EndMenu ();
        }

        glass (corner.x + em * 0.3f, ImGui::GetCursorScreenPos ().x);

        // The scene at the right, with a mark while it has changes that are not saved.

        const std::string name  = scene_name (services.scene);
        const bool        dirty = editor.has_unsaved_changes ();

        ImGui::PushFont (ui::bold ());

        const float  width = ImGui::CalcTextSize (name.c_str ()).x;
        const ImU32  tone  = ui::color (ui::theme ().text);
        const ImVec2 place (corner.x + size.x - width - em * 1.2f, corner.y + (size.y - ImGui::GetTextLineHeight ()) * 0.5f);

        glass (place.x - em * (dirty ? 1.4f : 0.7f), corner.x + size.x - em * 0.5f);

        list.AddText (place, tone, name.c_str ());
        if (dirty) list.AddCircleFilled ({ place.x - em * 0.7f, corner.y + size.y * 0.5f }, em * 0.25f, tone);

        ImGui::PopFont ();

        layers.Merge (&list);

        ImGui::EndMainMenuBar ();
    }

    void Workspace::draw_layout_menu ()
    {
        for (std::size_t i = 0; i < layout_count; ++i)
        {
            if (ui::menu_item (Icon::layout, Tint(i % tint_count), layouts[i].name)) set_layout (Layout(i));
            if (ImGui::IsItemHovered ()) ImGui::SetTooltip ("%s", layouts[i].help);
        }

        if (!own_layouts.empty ()) ImGui::Separator ();

        for (std::size_t i = 0; i < own_layouts.size (); ++i)
        {
            ImGui::PushID (int(i));
            if (ui::menu_item (Icon::star, Tint(i % tint_count), own_layouts[i].c_str ())) load_layout (own_layouts[i]);
            ImGui::PopID ();
        }

        ImGui::Separator ();
        if (ui::menu_item (Icon::save, Tint::violet, "Save or remove yours...")) open_preferences (int(Preferences_View::Page::layouts));

        ui::hint ("Drag the tabs to make your own.");
    }

    void Workspace::draw_theme_menu ()
    {
        const auto & all = themes->get_all ();
        const float  em  = ui::em ();

        // Chosen after the list: choosing does not change it, but it is safer not to depend on that.
        std::string chosen;

        for (std::size_t i = 0; i < all.size (); ++i)
        {
            const Theme & theme  = all[i];
            const ImVec2  corner = ImGui::GetCursorScreenPos ();
            const float   height = em * 2.1f, width = em * 15.f;

            ImGui::PushID (int(i));

            if (ImGui::Selectable ("##theme", theme.name == preferences.theme, ImGuiSelectableFlags_NoAutoClosePopups, { width, height })) chosen = theme.name;

            ImGui::PopID ();

            // A piece of the theme: its window with its colours.

            ImDrawList & list = *ImGui::GetWindowDrawList ();

            const ImVec2 from (corner.x + em * 0.2f, corner.y + em * 0.2f), to (corner.x + em * 6.7f, corner.y + height - em * 0.2f);

            list.AddRectFilled (from, to, ui::color (theme.window), em * 0.35f * ui::roundness ());

            ui::draw_gradient (list, { from.x + em * 0.3f, from.y + em * 0.25f }, { to.x - em * 0.3f, from.y + em * 0.6f }, theme, 1.f, em * 0.17f * ui::roundness ());

            for (std::size_t tint = 0; tint < tint_count; ++tint)
            {
                list.AddCircleFilled ({ from.x + em * (0.6f + float(tint) * 0.75f), from.y + em * 1.12f }, em * 0.25f, ui::color (theme.tints[tint]));
            }

            list.AddText ({ to.x + em * 0.7f, corner.y + (height - ImGui::GetTextLineHeight ()) * 0.5f }, ui::color (ui::theme ().text), theme.name.c_str ());
        }

        if (!chosen.empty ()) set_theme (chosen);

        ImGui::Separator ();

        if (ui::menu_item (Icon::pencil, Tint::pink, "Make your own...")) open_preferences (int(Preferences_View::Page::theme));
        item ("view.preferences", "All preferences...");

        ImGui::Separator ();

        // Kept while it is held: in the frame of the release it has to still say where it was left.
        ImGuiStorage & storage = *ImGui::GetStateStorage ();
        const ImGuiID  kept    = ImGui::GetID ("size kept");

        float percent = storage.GetFloat (kept, preferences.scale * 100.f);

        ImGui::SetNextItemWidth (em * 11.f);
        ui::slide               ("Size", percent, 70.f, 200.f, "%.0f %%", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::IsItemDeactivatedAfterEdit ()) set_scale (percent / 100.f);          // not while it moves: the bar would run away from the mouse

        if (ImGui::IsItemActive ()) storage.SetFloat (kept, percent);
        else                        storage.SetFloat (kept, preferences.scale * 100.f);

        ImGui::SameLine        ();
        ImGui::TextUnformatted ("Size");
    }

    void Workspace::play_full ()
    {
        services.editor  .play        ();
        services.debug_ui.set_visible (false);
    }

    void Workspace::draw_toolbar ()
    {
        const float em     = ui::em ();
        const float height = std::floor (em * 2.6f), side = std::floor (em * 1.9f), gap = std::floor (em * 0.25f);

        ImGui::PushStyleVar   (ImGuiStyleVar_WindowPadding, { std::floor (em * 0.5f), (height - side) * 0.5f });
        ImGui::PushStyleVar   (ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar   (ImGuiStyleVar_ItemSpacing, { gap, 0.f });
        ImGui::PushStyleColor (ImGuiCol_WindowBg, ui::color (ui::theme ().deep));

        const bool visible = ImGui::BeginViewportSideBar ("##toolbar", ImGui::GetMainViewport (), ImGuiDir_Up, height, bar_flags);

        ImGui::PopStyleColor ();
        ImGui::PopStyleVar   (2);

        if (visible)
        {
            Editor  & editor  = services.editor;
            Gizmo   & gizmo   = editor.get_gizmo ();
            Actions & actions = services.actions;

            const auto separate = [&] { ImGui::SameLine (0.f, em); };
            const auto next     = [&] { ImGui::SameLine (); };

            /// A button that does an action, with its name and its keys under the mouse.
            const auto button = [&] (const char * id, const char * action, Icon icon, Tint tint, const char * help, bool active)
            {
                if (ui::icon_button (id, icon, tint, actions.get_help (action, help).c_str (), active, side)) actions.run (action);
            };

            // With the space that there is between the buttons now, not the one pushed for the window.
            const Toolbar_Fit fit = fit_toolbar (ImGui::GetWindowWidth (), em, side, ImGui::GetStyle ().ItemSpacing.x);

            const char * steps_popup = nullptr;                     // opened after the menu that asks for it

            // What the handles do.

            button ("move",   "tool.move",   Icon::move,   Tint::teal, "Move",   gizmo.mode == Gizmo::Mode::move);
            next ();
            button ("rotate", "tool.rotate", Icon::rotate, Tint::teal, "Rotate", gizmo.mode == Gizmo::Mode::rotate);
            next ();
            button ("scale",  "tool.scale",  Icon::scale,  Tint::teal, "Scale",  gizmo.mode == Gizmo::Mode::scale);

            if (fit.options)
            {
                separate ();

                button ("local", "tool.local", gizmo.local ? Icon::axes : Icon::globe, Tint::teal, gizmo.local ? "Axes of the object. Click for the ones of the world" : "Axes of the world. Click for the ones of the object", gizmo.local);
                next ();
                button ("snap", "tool.snap", Icon::magnet, Tint::teal, "Move in steps. Ctrl does the opposite while it is held", gizmo.snaps);
                next ();
                if (ui::icon_button ("steps", Icon::down, Tint::teal, "Size of the steps", false, side)) steps_popup = "steps";
            }

            // Playing, in the middle if there is room.

            const bool editing = editor.get_mode () == Editor::Mode::editing;

            ImGui::SameLine (fit.play_x);

            // The colour goes from one to the other little by little.
            const float running = ui::animate (ImGui::GetID ("running"), editing ? 0.f : 1.f, 8.f);

            const char * const text = !fit.play_text ? "###play" : editing ? "Play###play" : "Stop###play";

            if (ui::big_button (text, editing ? Icon::play : Icon::stop, editing ? Tint::green : Tint::red, { fit.play_width, side }, editing ? ui::Button_Kind::primary : ui::Button_Kind::destroy, running > 0.f && running < 1.f ? &running : nullptr))
            {
                actions.run ("game.play");
            }
            if (ImGui::IsItemHovered ()) ImGui::SetTooltip ("%s", actions.get_help ("game.play", editing ? "Play" : "Stop and bring the scene back").c_str ());

            const bool paused = editor.get_mode () == Editor::Mode::paused;

            next ();
            ImGui::BeginDisabled (editing);
            button ("pause", "game.pause", Icon::pause, Tint::yellow, "Pause", paused);
            ImGui::EndDisabled ();
            next ();
            ImGui::BeginDisabled (!paused);
            button ("step", "game.step", Icon::step, Tint::yellow, "One frame", false);
            ImGui::EndDisabled ();
            next ();

            const std::string back = actions.get_keys ("view.full");
            const std::string full = back.empty () ? "Play in the whole window" : "Play in the whole window. " + back + " comes back";

            button ("full", "game.play_full", Icon::expand, Tint::green, full.c_str (), false);

            // The rest, at the right.

            ImGui::SameLine (fit.right_x);

            bool placed = false;

            const auto group = [&] { if (std::exchange (placed, true)) separate (); };

            if (fit.history)
            {
                group ();
                ImGui::BeginDisabled (!editor.can_undo ());
                button ("undo", "edit.undo", Icon::undo, Tint::blue, "Undo", false);
                ImGui::EndDisabled ();
                next ();
                ImGui::BeginDisabled (!editor.can_redo ());
                button ("redo", "edit.redo", Icon::redo, Tint::blue, "Redo", false);
                ImGui::EndDisabled ();
                next ();
                ImGui::BeginDisabled (!editing);
                button ("save", "file.save", Icon::save, Tint::blue, "Save", editor.has_unsaved_changes ());
                ImGui::EndDisabled ();
            }

            const char * list_popup = nullptr;

            if (fit.windows)
            {
                group ();
                button ("search", "view.palette", Icon::search, Tint::violet, "Search everything", false);
                next ();
                if (ui::icon_button ("layout", Icon::layout,  Tint::violet, "Places of the windows", false, side)) list_popup = "layout";
                next ();
                if (ui::icon_button ("theme",  Icon::palette, Tint::violet, "Colours and size",      false, side)) list_popup = "theme";
            }

            if (fit.has_more ())
            {
                if (std::exchange (placed, true)) next ();
                if (ui::icon_button ("rest", Icon::more, Tint::violet, "More", false, side)) list_popup = "rest";
            }

            ImGui::PopStyleVar ();                                          // the lists have the normal spacing

            if (list_popup) ImGui::OpenPopup (list_popup);

            if (ImGui::BeginPopup ("rest"))
            {
                if (!fit.windows)
                {
                    item ("view.palette");
                    if (ui::begin_menu (Icon::layout,  Tint::violet, "Layout")) { draw_layout_menu (); ImGui::EndMenu (); }
                    if (ui::begin_menu (Icon::palette, Tint::violet, "Theme"))  { draw_theme_menu  (); ImGui::EndMenu (); }
                }

                if (!fit.history)
                {
                    ImGui::Separator ();
                    item ("edit.undo");
                    item ("edit.redo");
                    item ("file.save");
                }

                if (!fit.options)
                {
                    ImGui::Separator ();
                    item ("tool.local");
                    item ("tool.snap");
                    if (ui::menu_item (Icon::down, Tint::teal, "Size of the steps...")) steps_popup = "steps";
                }

                ImGui::EndPopup ();
            }

            // Here and not inside the menu, or their names would be others.
            if (steps_popup) ImGui::OpenPopup (steps_popup);

            if (ImGui::BeginPopup ("layout")) { draw_layout_menu (); ImGui::EndPopup (); }
            if (ImGui::BeginPopup ("theme"))  { draw_theme_menu  (); ImGui::EndPopup (); }

            ImGui::SetNextWindowSize ({ em * 15.f, 0.f });

            if (ImGui::BeginPopup ("steps"))
            {
                ui::drag ("Move",   gizmo.move_step,  0.05f, 0.01f, 100.f);
                ui::drag ("Rotate", gizmo.angle_step, 0.5f,  0.5f,  180.f, "%.1f deg");
                ui::drag ("Scale",  gizmo.scale_step, 0.01f, 0.01f, 10.f);
                ImGui::EndPopup ();
            }
        }
        else
        {
            ImGui::PopStyleVar ();
        }

        ImGui::End ();
    }

    void Workspace::draw_status_bar ()
    {
        const float em = ui::em (), height = std::floor (em * 1.75f);

        ImGui::PushStyleVar   (ImGuiStyleVar_WindowPadding, { em * 0.6f, (height - ImGui::GetTextLineHeight ()) * 0.5f });
        ImGui::PushStyleVar   (ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleColor (ImGuiCol_WindowBg, ui::color (ui::theme ().deep));

        const bool visible = ImGui::BeginViewportSideBar ("##status", ImGui::GetMainViewport (), ImGuiDir_Down, height, bar_flags);

        ImGui::PopStyleColor ();
        ImGui::PopStyleVar   (2);

        if (visible)
        {
            using Level = Log_History::Level;

            const ImVec2 corner = ImGui::GetWindowPos (), size = ImGui::GetWindowSize ();
            ImDrawList & list   = *ImGui::GetWindowDrawList ();

            // At the right: what the editor is doing, and how fast.

            const Editor::Mode mode = services.editor.get_mode ();

            const char * const state = mode == Editor::Mode::editing ? "EDITING" : mode == Editor::Mode::playing ? "PLAYING" : "PAUSED";

            const float text_y = corner.y + (size.y - ImGui::GetTextLineHeight ()) * 0.5f;

            ImGui::PushFont (ui::bold (), ImGui::GetStyle ().FontSizeBase * 0.85f);

            const ImVec2 word  = ImGui::CalcTextSize (state);
            const float  right = corner.x + size.x - em * 0.5f, left = right - word.x - em * 1.2f;

            // The colour changes little by little, and the word with the click.
            const float playing = ui::animate (ImGui::GetID ("playing"), mode == Editor::Mode::playing ? 1.f : 0.f, 8.f);
            const float paused  = ui::animate (ImGui::GetID ("paused"),  mode == Editor::Mode::paused  ? 1.f : 0.f, 8.f);

            const Theme &   theme = ui::theme ();
            const Fill      green = filled (theme, Tint::green), yellow = filled (theme, Tint::yellow);

            // Editing is nothing happening: neutral. Playing and paused are filled.
            const auto mix = [&] (const glm::vec3 & rest, const glm::vec3 & play, const glm::vec3 & pause) { return mix_colors (mix_colors (rest, play, playing), pause, paused); };

            const Fill fill { mix (theme.raised, green.top, yellow.top), mix (theme.raised, green.bottom, yellow.bottom), mix (theme.text, green.front, yellow.front) };

            ui::draw_fill (list, { left, corner.y + em * 0.25f }, { right, corner.y + size.y - em * 0.25f }, fill, em * ui::roundness ());
            list.AddText  ({ left + em * 0.6f, corner.y + (size.y - word.y) * 0.5f }, ui::color (fill.front), state);

            ImGui::PopFont ();

            char counts[96];
            std::snprintf (counts, sizeof(counts), "%zu entities     %.0f FPS", services.registry.alive_count (), double(services.kernel.get_fps ()));

            const float counts_x = left - ImGui::CalcTextSize (counts).x - em * 1.2f;

            list.AddText ({ counts_x, text_y }, ui::color (ui::theme ().dim), counts);

            // Before them, how to take or leave the mouse of the game.
            const Input & keys = services.input;

            const char * const hint = mode != Editor::Mode::playing || !keys.wants_mouse () || keys.is_menu_open () ? nullptr
                                    : keys.is_mouse_hidden () ? "Esc frees the mouse" : "Click the scene to play";

            const float hint_x = hint ? counts_x - ImGui::CalcTextSize (hint).x - em * 1.2f : counts_x;

            if (hint) list.AddText ({ hint_x, text_y }, ui::color (ui::theme ().get (Tint::teal)), hint);

            // At the left: the last message. A click opens the console.

            const Icon icon  = last_level == int(Level::error) ? Icon::error : last_level == int(Level::warning) ? Icon::warning : Icon::info;
            const Tint color = last_level == int(Level::error) ? Tint::red   : last_level == int(Level::warning) ? Tint::yellow  : Tint::teal;

            const float room = std::max (hint_x - corner.x - em * 2.f, 1.f);

            ImGui::SetCursorScreenPos (corner);
            if (ImGui::InvisibleButton ("message", { room, size.y })) focus (Panel::console);

            ui::draw_icon     (list, icon, { corner.x + em * 0.6f, corner.y + (size.y - em) * 0.5f }, em, ui::color (color));
            list.PushClipRect (corner, { corner.x + room, corner.y + size.y }, true);
            list.AddText      ({ corner.x + em * 2.f, text_y }, ui::color (ImGui::IsItemHovered () ? ui::theme ().text : ui::theme ().dim), last_message.c_str ());
            list.PopClipRect  ();
        }

        ImGui::End ();
    }

    // ------------------------------------------------------------------------
    // Layouts

    void Workspace::build_layout (ImGuiID dock, Layout layout)
    {
        const ImGuiViewport & screen = *ImGui::GetMainViewport ();

        ImGui::DockBuilderRemoveNode  (dock);
        ImGui::DockBuilderAddNode     (dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodePos  (dock, screen.WorkPos);
        ImGui::DockBuilderSetNodeSize (dock, screen.WorkSize);

        const auto put = [] (Panel panel, ImGuiID node) { ImGui::DockBuilderDockWindow ((std::string("###") + to_text (panel)).c_str (), node); };

        const auto split = [] (ImGuiID & node, ImGuiDir side, float part)
        {
            ImGuiID piece = 0;
            ImGui::DockBuilderSplitNode (node, side, part, &piece, &node);
            return piece;
        };

        const auto show_only = [this] (std::initializer_list< Panel > list)
        {
            open.fill (false);
            for (const Panel panel : list) open[std::size_t(panel)] = true;
        };

        ImGuiID middle = dock;

        floating->clear ();

        // With one screen there is nowhere else to put them.
        const ImGuiPlatformMonitor * const other = find_other_monitor ();

        if (layout == Layout::two_screens && !other) layout = Layout::classic;

        open.fill (true);
        open[std::size_t(Panel::material)]  = false;
        open[std::size_t(Panel::animation)] = false;

        switch (layout)
        {
            case Layout::director:
            {
                ImGuiID       right = split (middle, ImGuiDir_Right, 0.25f);
                const ImGuiID top   = split (right,  ImGuiDir_Up,    0.38f);

                put (Panel::hierarchy, top);   put (Panel::assets,  top);
                put (Panel::material,  right);  put (Panel::animation, right);
                put (Panel::inspector, right); put (Panel::world,   right);
                put (Panel::console,   right); put (Panel::profiler, right); put (Panel::stats, right); put (Panel::project, right);

                show_only ({ Panel::scene, Panel::hierarchy, Panel::assets, Panel::inspector, Panel::world });
                break;
            }

            case Layout::artist:
            {
                ImGuiID       left  = split (middle, ImGuiDir_Left,  0.27f);
                ImGuiID       right = split (middle, ImGuiDir_Right, 0.31f);
                const ImGuiID below = split (right,  ImGuiDir_Down,  0.30f);

                put (Panel::assets,    left);
                put (Panel::world,     right); put (Panel::material, right); put (Panel::inspector, right);
                put (Panel::animation, left);
                put (Panel::hierarchy, below);
                put (Panel::console,   left);  put (Panel::profiler, left); put (Panel::stats, left); put (Panel::project, left);

                show_only ({ Panel::scene, Panel::assets, Panel::world, Panel::inspector, Panel::hierarchy });
                break;
            }

            case Layout::engineer:
            {
                ImGuiID       below  = split (middle, ImGuiDir_Down,  0.42f);
                const ImGuiID corner = split (below,  ImGuiDir_Right, 0.40f);
                const ImGuiID right  = split (middle, ImGuiDir_Right, 0.26f);
                const ImGuiID left   = split (middle, ImGuiDir_Left,  0.26f);

                put (Panel::animation, below);  put (Panel::profiler,  below);  put (Panel::assets, below);
                put (Panel::console,   corner);
                put (Panel::stats,     right);  put (Panel::material, right); put (Panel::inspector, right); put (Panel::world, right); put (Panel::project, right);
                put (Panel::hierarchy, left);
                break;
            }

            case Layout::two_screens:
            {
                const ImGuiID right = split (middle, ImGuiDir_Right, 0.23f);
                const ImGuiID left  = split (middle, ImGuiDir_Left,  0.23f);

                put (Panel::hierarchy, left);
                put (Panel::inspector, right); put (Panel::world, right); put (Panel::project, right); put (Panel::stats, right);

                // A window over all the other screen, which is maximised when it is there.
                const ImVec2 corner (other->WorkPos.x, other->WorkPos.y + ui::px (32.f));
                const ImVec2 size   (other->WorkSize.x, other->WorkSize.y - ui::px (32.f));

                ImGuiID above = ImGui::DockBuilderAddNode (0, ImGuiDockNodeFlags_None);

                ImGui::DockBuilderSetNodePos  (above, corner);
                ImGui::DockBuilderSetNodeSize (above, size);

                const ImGuiID below = split (above, ImGuiDir_Down, 0.34f);

                put (Panel::assets,  above); put (Panel::animation, above); put (Panel::material, above);
                put (Panel::console, below); put (Panel::profiler,  below);

                ImGui::DockBuilderFinish (above);

                floating->maximize (Panel::assets, { { corner.x + size.x * 0.1f, corner.y + size.y * 0.1f }, { size.x * 0.8f, size.y * 0.8f } });
                break;
            }

            default:
            {
                const ImGuiID right = split (middle, ImGuiDir_Right, 0.23f);
                const ImGuiID below = split (middle, ImGuiDir_Down,  0.30f);
                const ImGuiID left  = split (middle, ImGuiDir_Left,  0.23f);

                put (Panel::hierarchy, left);
                put (Panel::inspector, right); put (Panel::world,    right); put (Panel::project, right); put (Panel::material, right);
                put (Panel::animation, below); put (Panel::assets,    below); put (Panel::console,  below); put (Panel::profiler, below); put (Panel::stats, below);

                if (layout == Layout::stage) show_only ({ Panel::scene });
            }
        }

        put (Panel::scene, middle);

        ImGui::DockBuilderFinish (dock);

        // Of the windows that share a place, the last one of these is the one that is seen.

        for (const Panel panel : { Panel::project, Panel::stats, Panel::profiler, Panel::console, Panel::animation, Panel::material, Panel::world, Panel::assets, Panel::inspector, Panel::hierarchy, Panel::scene })
        {
            if (layout == Layout::engineer && (panel == Panel::assets || panel == Panel::inspector)) continue;
            if (layout == Layout::artist   &&  panel == Panel::inspector) continue;
            if (layout == Layout::director &&  panel == Panel::assets)    continue;

            const ImGuiID window = ImHashStr ((std::string("###") + to_text (panel)).c_str ());

            const ImGuiWindow         * existing = ImGui::FindWindowByID (window);
            const ImGuiWindowSettings * settings = ImGui::FindWindowSettingsByID (window);

            const ImGuiID place = existing ? existing->DockId : settings ? settings->DockId : 0;

            if (ImGuiDockNode * node = ImGui::DockBuilderGetNode (place)) node->SelectedTabId = ImHashStr ("#TAB", 0, window);
        }

        ImGui::MarkIniSettingsDirty ();
    }

    void Workspace::build_detached (Panel panel)
    {
        const ImGuiViewport        & main  = *ImGui::GetMainViewport ();
        const ImGuiPlatformMonitor * other = find_other_monitor ();

        // With one screen it floats over the main window, and is a window of its own when taken out of it.
        const ImVec2 from = other ? other->WorkPos  : main.WorkPos;
        const ImVec2 room = other ? other->WorkSize : main.WorkSize;
        const float  part = other ? 0.6f : 0.5f;

        const ImGuiID node = ImGui::DockBuilderAddNode (0, ImGuiDockNodeFlags_None);

        ImGui::DockBuilderSetNodePos  (node, { from.x + room.x * (1.f - part) * 0.5f, from.y + room.y * (1.f - part) * 0.5f });
        ImGui::DockBuilderSetNodeSize (node, { room.x * part, room.y * part });
        ImGui::DockBuilderDockWindow  ((std::string("###") + to_text (panel)).c_str (), node);
        ImGui::DockBuilderFinish      (node);

        focus (panel);
        ImGui::MarkIniSettingsDirty ();
    }

    void Workspace::draw_tab_menu ()
    {
        const ImGuiContext & context = *ImGui::GetCurrentContext ();

        for (std::size_t i = 0; i < panel_count; ++i)
        {
            const ImGuiWindow * const window = open[i] ? ImGui::FindWindowByName ((std::string("###") + panels[i].name).c_str ()) : nullptr;

            if (!window) continue;

            if (context.NavWindow && context.NavWindow->RootWindow == window) last_panel = int(i);

            if (!window->DockIsActive || !window->DockNode || context.HoveredWindow != window->DockNode->HostWindow) continue;

            if (ImGui::IsMouseReleased (ImGuiMouseButton_Right) && window->DC.DockTabItemRect.Contains (ImGui::GetMousePos ()))
            {
                menu_panel = int(i);
                ImGui::OpenPopup ("tab menu");
            }
        }

        if (!ImGui::BeginPopup ("tab menu")) return;

        if (ui::menu_item (Icon::layout, Tint::violet, "Move to a new window")) detach (Panel(menu_panel));
        if (ui::menu_item (panels[menu_panel].icon, panels[menu_panel].tint, "Close")) set_open (Panel(menu_panel), false);

        ImGui::EndPopup ();
    }

    // ------------------------------------------------------------------------
    // Dialogs

    void Workspace::draw_dialogs ()
    {
        const float  em = ui::em ();
        const ImVec2 button (em * 8.f, em * 2.f);

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;

        // ---- Changes that are not saved.

        if (waiting && !asks_name && !ImGui::IsPopupOpen ("Changes that are not saved")) open_dialog ("Changes that are not saved");

        if (ImGui::BeginPopupModal ("Changes that are not saved", nullptr, flags))
        {
            ui::icon_text  (Icon::warning, Tint::yellow, (scene_name (services.scene) + " has changes that are not saved.").c_str ());
            ImGui::Text    ("Save them before you %s?", waiting_for.c_str ());
            ImGui::Dummy   ({ 0.f, em * 0.4f });

            // The answer runs what was waiting, or forgets it.

            const auto close = [this] { ImGui::CloseCurrentPopup (); return std::exchange (waiting, nullptr); };

            if (ui::big_button ("Save", Icon::save, Tint::green, button, ui::Button_Kind::primary)) save (close ());
            ImGui::SameLine ();
            if (ui::big_button ("Don't save", Icon::trash, Tint::red, button)) close () ();
            ImGui::SameLine ();
            if (ImGui::Button ("Cancel", button) || ImGui::IsKeyPressed (ImGuiKey_Escape, false)) close ();

            ImGui::EndPopup ();
        }

        // ---- A name for the scene.

        if (asks_name && !ImGui::IsPopupOpen ("Save the scene as")) open_dialog ("Save the scene as");

        if (ImGui::BeginPopupModal ("Save the scene as", nullptr, flags))
        {
            if (ImGui::IsWindowAppearing ()) ImGui::SetKeyboardFocusHere ();

            ImGui::SetNextItemWidth (em * 20.f);

            const bool entered = ImGui::InputTextWithHint ("##name", "Name", new_name, sizeof(new_name), ImGuiInputTextFlags_EnterReturnsTrue);

            const bool        valid  = new_name[0] && std::ranges::all_of (std::string_view(new_name), [] (char c) { return std::isalnum (std::uint8_t(c)) || c == '_' || c == '-' || c == ' '; });
            const std::string path   = std::string("scenes/") + new_name + ".json";
            const bool        exists = valid && std::filesystem::exists (services.resources.get_root () + path);

            if      (new_name[0] && !valid) ui::hint ("Only letters without accents, numbers, spaces, - and _");
            else if (exists)                ImGui::TextColored (ui::color4 (Tint::orange), "It replaces the scene with that name.");
            else                            ImGui::TextDisabled ("%s", path.c_str ());

            ImGui::Dummy         ({ 0.f, em * 0.4f });
            ImGui::BeginDisabled (!valid);

            if ((ui::big_button (exists ? "Replace###save" : "Save###save", Icon::save, exists ? Tint::orange : Tint::green, button, exists ? ui::Button_Kind::destroy : ui::Button_Kind::primary) || (entered && !exists)) && valid)
            {
                asks_name = false;
                ImGui::CloseCurrentPopup ();
                services.editor.save_as (path);
                notify_saved ();

                auto then = std::exchange (after_saving, nullptr);
                if (!services.editor.has_unsaved_changes ()) after_picture = std::move(then);
            }

            ImGui::EndDisabled ();
            ImGui::SameLine    ();

            if (ImGui::Button ("Cancel", button) || ImGui::IsKeyPressed (ImGuiKey_Escape, false))
            {
                asks_name    = false;
                after_saving = nullptr;
                ImGui::CloseCurrentPopup ();
            }

            ImGui::EndPopup ();
        }
    }

    void Workspace::draw_project_dialogs ()
    {
        const float  em = ui::em ();
        const ImVec2 button (em * 8.f, em * 2.f);

        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;

        // ---- A new project.

        if (asks_project && !ImGui::IsPopupOpen ("New project")) open_dialog ("New project");

        if (ImGui::BeginPopupModal ("New project", nullptr, flags))
        {
            if (ImGui::IsWindowAppearing ()) ImGui::SetKeyboardFocusHere ();

            ImGui::SetNextItemWidth (em * 24.f);
            ImGui::InputTextWithHint ("##name", "Name of the game", new_name, sizeof(new_name));
            ui::hint     ("A folder with that name is created inside the one that you choose.");
            ImGui::Dummy ({ 0.f, em * 0.4f });

            draw_templates ();
            ImGui::Dummy ({ 0.f, em * 0.4f });

            const auto close = [this] { asks_project = false; ImGui::CloseCurrentPopup (); };

            ImGui::BeginDisabled (!new_name[0]);

            if (ui::big_button ("Choose the folder", Icon::assets, Tint::green, { em * 13.f, button.y }, ui::Button_Kind::primary))
            {
                if (const auto parent = platform::pick_folder ("Folder for the project"))
                {
                    const std::filesystem::path folder = *parent / platform::from_utf8 (to_file_name (new_name));

                    try
                    {
                        create_project (folder, new_name, get_engine_assets (), new_templates[std::size_t(new_template)].id);
                        change_project (platform::to_utf8 (folder));
                    }
                    catch (const std::exception & exception) { problem = exception.what (); }

                    close ();
                }
            }

            ImGui::EndDisabled ();
            ImGui::SameLine    ();
            if (ImGui::Button ("Cancel", button) || ImGui::IsKeyPressed (ImGuiKey_Escape, false)) close ();

            ImGui::EndPopup ();
        }

        // ---- Something went wrong.

        if (!problem.empty () && !asks_project && !ImGui::IsPopupOpen ("Something went wrong")) open_dialog ("Something went wrong");

        if (ImGui::BeginPopupModal ("Something went wrong", nullptr, flags))
        {
            ui::icon_text (Icon::error, Tint::red, problem.c_str ());
            ImGui::Dummy  ({ 0.f, em * 0.4f });

            if (ImGui::Button ("Close", button) || ImGui::IsKeyPressed (ImGuiKey_Escape, false)) { problem.clear (); ImGui::CloseCurrentPopup (); }

            ImGui::EndPopup ();
        }
    }

    void Workspace::write_script_support_once ()
    {
        // In the first frame: the game has registered its components by then. Never for a finished game.
        if (wrote_script_support || services.debug_ui.is_locked ()) return;

        wrote_script_support = true;
        write_script_support (std::filesystem::current_path (), services.types);
    }

    void Workspace::draw_about ()
    {
        if (!shows_about) return;

        const float em = ui::em ();

        ImGui::SetNextWindowPos (ImGui::GetMainViewport ()->GetCenter (), ImGuiCond_Appearing, { 0.5f, 0.5f });

        if (ui::begin_panel ("About", Icon::cube, Tint::pink, &shows_about, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
        {
            const float width = em * 24.f;

            // The window is as wide as its text: the paint would have nothing to fill the first time.
            ImGui::Dummy ({ width, 0.f });

            const float height = ui::paint_header (em * 8.f, 0.75f, true);

            ImDrawList & list = *ImGui::GetWindowDrawList ();
            const ImVec2 corner (ImGui::GetCursorScreenPos ().x, ImGui::GetCurrentWindow ()->InnerRect.Min.y);

            ui::draw_glass (list, { corner.x, corner.y + em }, { corner.x + em * 17.f, corner.y + em * 5.4f }, em * 0.8f * ui::roundness ());
            ui::draw_logo  (list, { corner.x + em * 0.7f, corner.y + em * 1.7f }, em * 3.f);

            ImGui::PushFont (ui::bold (), ImGui::GetStyle ().FontSizeBase * 1.7f);
            list.AddText    ({ corner.x + em * 4.5f, corner.y + em * 1.5f }, ui::color (ui::theme ().text), "Genesis Engine");
            ImGui::PopFont  ();
            list.AddText    ({ corner.x + em * 4.5f, corner.y + em * 3.8f }, ui::color (ui::theme ().text), "Miguel Rodriguez Gallego");

            ImGui::SetCursorScreenPos (corner);
            ImGui::Dummy         ({ width, height });
            ImGui::TextUnformatted ("A 3D engine written from scratch in C++20 and OpenGL 3.3.");
            ImGui::Text          ("Version %s", get_engine_version ().to_text ().c_str ());
            ImGui::TextDisabled  ("With SDL2, GLAD, GLM, Dear ImGui %s and Bullet. MIT license.", IMGUI_VERSION);
        }

        ui::end_panel ();
    }

    // ------------------------------------------------------------------------
    // editor.ini

    void Workspace::add_settings ()
    {
        ImGuiSettingsHandler handler;

        handler.TypeName = "Editor";
        handler.TypeHash = ImHashStr ("Editor");
        handler.UserData = this;

        handler.ReadOpenFn = [] (ImGuiContext * , ImGuiSettingsHandler * self, const char * ) { return self->UserData; };

        handler.ReadLineFn = [] (ImGuiContext * , ImGuiSettingsHandler * , void * entry, const char * line)
        {
            Workspace & workspace = *static_cast< Workspace * >(entry);

            const char * const equals = std::strchr (line, '=');

            if (!equals) return;

            const std::string_view name (line, std::size_t(equals - line));
            const char * const     value = equals + 1;

            // Only once, and they are kept in the preferences from then on.
            if (workspace.reads_old_look && name == "Theme")
            {
                // "Genesis" was the one that nobody had chosen.
                if (std::strcmp (value, "Genesis") != 0) workspace.preferences.theme = value;
                workspace.change_preferences ();
            }
            if (workspace.reads_old_look && name == "Size")
            {
                workspace.preferences.scale = std::clamp (float(std::atof (value)), 0.7f, 2.f);
                workspace.change_preferences ();
            }

            workspace.floating->read (name, value);

            if (name == "Device")       workspace.device.choose (value);
            if (name == "DeviceTurned") workspace.device.turned = std::atoi (value) != 0;
            if (name == "DeviceOwn")    sscanf_s (value, "%d,%d", &workspace.device.own.x, &workspace.device.own.y);

            if (name == "Screen") workspace.screen_scale = std::clamp (float(std::atof (value)), 1.f, 4.f);

            for (std::size_t i = 0; i < panel_count; ++i) if (name == panels[i].name) workspace.open[i] = std::atoi (value) != 0;
        };

        handler.WriteAllFn = [] (ImGuiContext * , ImGuiSettingsHandler * self, ImGuiTextBuffer * text)
        {
            const Workspace & workspace = *static_cast< const Workspace * >(self->UserData);

            text->appendf ("[%s][Window]\n", self->TypeName);
            text->appendf ("Screen=%.2f\n", double(workspace.screen_scale));
            text->appendf ("Device=%s\nDeviceTurned=%d\nDeviceOwn=%d,%d\n", devices[workspace.device.device].name, workspace.device.turned ? 1 : 0, workspace.device.own.x, workspace.device.own.y);

            for (std::size_t i = 0; i < panel_count; ++i) text->appendf ("%s=%d\n", panels[i].name, workspace.open[i] ? 1 : 0);

            workspace.floating->write (*text);

            text->append ("\n");
        };

        ImGui::AddSettingsHandler (&handler);
    }

}
