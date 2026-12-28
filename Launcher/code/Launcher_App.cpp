// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <core/Version.hpp>
#include <editor/Preferences.hpp>
#include <launcher/Backup.hpp>
#include <launcher/Download.hpp>
#include <launcher/Start_Menu.hpp>

#include <SDL.h>
#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace launcher_app
{

    namespace platform = engine::platform;

    namespace
    {

        /// The window sleeps while nothing happens: a worker wakes it.
        void wake ()
        {
            SDL_Event event {};
            event.type = SDL_USEREVENT;
            SDL_PushEvent (&event);
        }

        std::vector< std::uint8_t > read_bytes (const fs::path & file)
        {
            std::ifstream in (file, std::ios::binary);

            return { std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >() };
        }

        std::string read_text (const fs::path & file)
        {
            const auto bytes = read_bytes (file);
            return { bytes.begin (), bytes.end () };
        }

        std::int64_t written_at (const fs::path & file)
        {
            std::error_code error;
            const auto      time = fs::last_write_time (file, error);

            if (error) return 0;

            return std::chrono::duration_cast< std::chrono::seconds >(std::chrono::clock_cast< std::chrono::system_clock >(time).time_since_epoch ()).count ();
        }

    }

    Launcher_App::Launcher_App (fs::path releases_folder)
    :
        files      (platform::get_user_folder ()),
        local      (platform::get_local_folder ()),
        test_source(std::move(releases_folder)),
        paints     (std::make_unique< engine::Paints >()),
        themes     (files),
        versions   (local / "Versions")
    {
        engine::Preferences preferences;

        // Read and never written: the editor owns that file.
        if (const auto kept = files.read ("preferences.json"))
        {
            try { preferences = engine::Preferences::from_text (*kept); } catch (const std::exception & ) {}
        }

        themes.load ();

        theme_name        = preferences.theme;
        style.scale       = preferences.scale;
        style.corners     = preferences.corners;
        style.spacing     = preferences.spacing;
        style.less_motion = preferences.less_motion;
        recent            = preferences.recent_projects;

        ui::load_fonts ();
        ui::set_paints (paints.get ());

        settings = Launcher_Settings::from_text (files.read ("launcher.json").value_or (""));
        list     = Project_List::from_text (files.read ("projects.json").value_or (""));

        settings.path = platform::to_utf8 (platform::get_executable ());

        in_start_menu = has_start_menu ();

        // A newer launcher that is run takes the place of the copy of the Start menu.
        const auto copied = engine::Version::from_text (settings.shortcut_version);

        if (in_start_menu && (!copied || engine::get_engine_version () > *copied)) set_start_menu (true);

        save_settings ();

        new_where = platform::to_utf8 (platform::get_documents_folder () / "Genesis Projects");

        arena  = load_resource_picture (L"ARENA");
        sunset = load_resource_picture (L"SUNSET");

        versions.clean_partial ();
        refresh_engines  ();
        refresh_releases (false);
        scan_projects    ();
    }

    Launcher_App::~Launcher_App ()
    {
        install_worker.request_stop ();
        fetch_worker  .request_stop ();

        // Before the members that they use go away.
        check_worker = {};
        install_worker = {};
        fetch_worker   = {};
        scan_worker    = {};

        ui::set_paints (nullptr);
    }

    void Launcher_App::say (std::string what, bool bad)
    {
        notice        = std::move(what);
        notice_is_bad = bad;
        notice_until  = ImGui::GetTime () + 8.0;
    }

    void Launcher_App::save_settings () { files.write ("launcher.json", settings.to_text ()); }
    void Launcher_App::save_list     () { files.write ("projects.json", list.to_text ()); }

    // ---- Releases

    void Launcher_App::refresh_releases (bool asked)
    {
        const fs::path kept = local / "releases.json";

        if (!test_source.empty ())
        {
            const auto found = read_releases (read_text (test_source / "releases.json"), true);

            releases       = found.value_or (std::vector< Release >{});
            releases_state = found ? "" : "The folder has no releases.json.";
            return;
        }

        if (releases.empty ())
        {
            if (const auto found = read_releases (read_text (kept))) { releases = *found; releases_date = written_at (kept); }
        }

        // GitHub takes 60 questions an hour: at the start only after one hour, by hand once a minute.
        if (is_fetching || (asked ? now_seconds () - last_ask < 60 : now_seconds () - releases_date < 3600)) return;

        last_ask    = now_seconds ();
        is_fetching = true;

        fetch_worker = std::jthread ([this] (std::stop_token stop)
        {
            Fetched answer;

            const Download_Result result = download (releases_address, [&answer] (std::span< const std::uint8_t > bytes)
            {
                answer.body.append (bytes.begin (), bytes.end ());
                return true;
            },
            8 * 1024 * 1024, stop);

            answer.status = int(result.status);
            answer.until  = result.until;

            { const std::lock_guard lock (guard); fetched = std::move(answer); }
            wake ();
        });
    }

    // ---- Engines

    void Launcher_App::refresh_engines ()
    {
        engines.clear ();
        homes  .clear ();

        for (const Installed & installed : versions.list ())
        {
            engines.push_back ({ installed.version.to_text (), installed.version, false });
            homes  .push_back ({ installed.folder, installed.date, installed.get_size () });
        }

        for (const Build & build : settings.builds)
        {
            std::error_code error;
            const fs::path  program = build.folder / editor_name;

            if (!fs::is_regular_file (program, error)) continue;

            engines.push_back ({ build.name, read_build_version (build.folder), true });
            homes  .push_back ({ build.folder, written_at (program), 0 });
        }
    }

    const Engine_Ref * Launcher_App::default_engine () const { return find_default (engines, settings.default_engine); }

    const Release * Launcher_App::release_of (const engine::Version & version) const
    {
        const auto found = std::ranges::find_if (releases, [&version] (const Release & release) { return release.is_usable && release.version == version; });

        return found == releases.end () ? nullptr : &*found;
    }

    bool Launcher_App::shows_first_start () const
    {
        return !dismissed_first && list.all.empty () && recent.empty () && settings.builds.empty ()
            && (opens_demo_after || engines.empty ());
    }

    // ---- Projects

    void Launcher_App::scan_projects ()
    {
        if (is_scanning) { scan_again = true; return; }

        list.merge_recent (recent);
        is_scanning = true;

        std::map< std::string, std::int64_t > have;
        for (const auto & [folder, picture] : pictures) have[folder] = picture.first;

        scan_worker = std::jthread ([this, known = list.all, have] (std::stop_token stop)
        {
            std::vector< Scanned > found;

            for (const Known_Project & project : known)
            {
                if (stop.stop_requested ()) return;

                Scanned one { read_project_info (project), std::nullopt };

                if (is_hidden (project, one.info)) continue;

                // A picture that has not changed is not read again.
                if (!one.info.picture.empty ())
                {
                    const auto         before = have.find (one.info.folder);
                    const std::int64_t time   = written_at (one.info.picture);
                    std::error_code    error;

                    if ((before == have.end () || before->second != time) && fs::file_size (one.info.picture, error) < 32 * 1024 * 1024 && !error)
                    {
                        one.pixels = decode_picture (read_bytes (one.info.picture));
                    }
                }

                found.push_back (std::move(one));
            }

            { const std::lock_guard lock (guard); scanned = std::move(found); }
            wake ();
        });
    }

    void Launcher_App::add_folder (const fs::path & given)
    {
        const fs::path  folder = given.filename () == engine::Project::file_name ? given.parent_path () : given;
        std::error_code error;

        if (!fs::is_regular_file (folder / engine::Project::file_name, error))
        {
            say (platform::to_utf8 (folder) + " has no project.json: it is not a project.", true);
            return;
        }

        Known_Project & known = list.find_or_add (folder);

        known.hidden = 0;
        known.opened = now_seconds ();

        save_list ();
        scan_projects ();
        page = Page::projects;
    }

    void Launcher_App::add_build ()
    {
        const auto folder = platform::pick_folder ("The folder of your build, with Genesis_Engine.exe");

        if (!folder) return;

        std::error_code error;

        if (!fs::is_regular_file (*folder / editor_name, error)) { say ("There is no Genesis_Engine.exe in that folder.", true); return; }

        if (std::ranges::none_of (settings.builds, [&folder] (const Build & build) { return build.folder == *folder; }))
        {
            std::string name = "My build";

            for (int i = 2; std::ranges::any_of (settings.builds, [&name] (const Build & build) { return build.name == name; }); ++i) name = "My build " + std::to_string (i);

            settings.builds.push_back ({ name, *folder });
            save_settings ();
        }

        refresh_engines ();
        dismissed_first = true;
        page = Page::versions;
    }

    bool Launcher_App::start_editor (const std::string & engine, const std::vector< std::string > & arguments)
    {
        for (std::size_t i = 0; i < engines.size (); ++i)
        {
            if (engines[i].name != engine) continue;

            if (platform::launch (homes[i].folder / editor_name, arguments, homes[i].folder))
            {
                wants_minimize = true;
                return true;
            }

            break;
        }

        say ("Windows did not start " + engine + ".", true);
        return false;
    }

    void Launcher_App::open_with (const std::string & folder, const std::string & engine)
    {
        Known_Project & known = list.find_or_add (platform::from_utf8 (folder));

        known.version = engine;
        save_list ();
        open_project (folder);
    }

    void Launcher_App::open_project (const std::string & folder)
    {
        std::error_code error;

        if (!fs::is_regular_file (platform::from_utf8 (folder) / engine::Project::file_name, error)) { say ("The folder is not there.", true); scan_projects (); return; }

        Known_Project & known = list.find_or_add (platform::from_utf8 (folder));
        const Project_Info info = read_project_info (known);

        const Open_Choice choice = choose (info.made_with, engines, settings.default_engine, known.version, known.accepted);

        if (choice.action == Open_Choice::Action::nothing_installed)
        {
            say ("Install a version first, or add a build of yours.", true);
            page = Page::versions;
            return;
        }

        if (choice.action != Open_Choice::Action::open) { question = choice; question_folder = folder; return; }

        // Without the copy that it needs, it does not open.
        if (choice.needs_copy)
        {
            try { make_backup (platform::from_utf8 (folder), local / "Backups"); }
            catch (const std::exception & exception) { say (std::string("The copy of the project could not be made, so it was not opened. ") + exception.what (), true); return; }
        }

        if (!start_editor (choice.engine, { "--project", folder })) return;

        known.opened = now_seconds ();
        known.hidden = 0;
        save_list ();
        scan_projects ();
    }

    void Launcher_App::set_start_menu (bool on)
    {
        if (!engine::launcher::set_start_menu (on, platform::get_executable (), local)) say ("The entry of the Start menu could not be changed.", true);

        in_start_menu             = has_start_menu ();
        settings.shortcut_version = in_start_menu ? engine::get_engine_version ().to_text () : "";
        save_settings ();
    }

    void Launcher_App::read_templates ()
    {
        if (templates_of == new_engine) return;

        templates_of = new_engine;

        const std::string chosen = chosen_template < int(templates.size ()) ? templates[std::size_t(chosen_template)].id : "empty";

        for (const Picture & picture : template_pictures) if (picture.texture) glDeleteTextures (1, &picture.texture);

        // Without an engine, the two that every version has.
        fs::path home;

        for (std::size_t i = 0; i < engines.size (); ++i) if (engines[i].name == new_engine) home = homes[i].folder;

        templates       = engine::list_templates (home);
        chosen_template = 0;
        template_pictures.clear ();

        for (std::size_t i = 0; i < templates.size (); ++i)
        {
            if (templates[i].id == chosen) chosen_template = int(i);

            const fs::path & file = templates[i].picture;

            template_pictures.push_back (file.empty () ? Picture{} : make_texture (decode_picture (read_bytes (file))));
        }
    }

    void Launcher_App::create_project ()
    {
        const std::string name = engine::to_file_name (new_name);
        const fs::path    folder = platform::from_utf8 (new_where) / platform::from_utf8 (name);
        std::error_code   error;

        if (new_name.empty () || new_where.empty ())                        { say ("Give it a name and a place.", true); return; }
        if (!folder.is_absolute ())                                         { say ("Choose a whole path, as D:/Games.", true); return; }
        if (fs::exists (folder, error) && !fs::is_empty (folder, error))    { say (platform::to_utf8 (folder) + " is there already and is not empty.", true); return; }

        const std::string shown = platform::to_utf8 (folder);

        // The engine writes the project, with its own template.
        if (!start_editor (new_engine, { "--project", shown, "--create", templates[std::size_t(chosen_template)].id, "--name", new_name })) return;

        Known_Project & known = list.find_or_add (folder);

        known.opened  = now_seconds ();
        known.version = new_engine;
        known.accepted.clear ();

        save_list ();
        page = Page::projects;
        say ("Creating " + new_name + ". It appears here when it is ready.");
    }

    void Launcher_App::open_demo ()
    {
        const Engine_Ref * const engine = default_engine ();

        if (!engine) return;

        const fs::path  where = platform::from_utf8 (new_where);
        fs::path        folder = where / "Orb Arena";
        std::error_code error;

        // Always a copy of its own: saving in the installed one would be lost with the version.
        for (int i = 2; fs::exists (folder, error) && !fs::is_empty (folder, error) && !fs::is_regular_file (folder / engine::Project::file_name, error); ++i)
        {
            folder = where / ("Orb Arena " + std::to_string (i));
        }

        std::vector< std::string > arguments { "--project", platform::to_utf8 (folder) };

        if (!fs::is_regular_file (folder / engine::Project::file_name, error)) arguments.insert (arguments.end (), { "--create", "orb-arena", "--name", "Orb Arena" });

        const std::string name = engine->name;

        if (!start_editor (name, arguments)) return;

        list.find_or_add (folder).opened = now_seconds ();
        save_list ();
        dismissed_first = true;
    }

    // ---- Versions

    void Launcher_App::install (const Release & release)
    {
        if (install_state.running) { say ("One install at a time."); return; }

        install_state = { .running = true, .name = release.version.to_text (), .total = std::max< std::uint64_t > (release.size, 1), .error = {} };

        const Fetch fetch = test_source.empty () ? fetch_from_web () : fetch_from_folder (test_source);

        install_worker = std::jthread ([this, release, fetch] (std::stop_token stop)
        {
            std::string error;
            bool        cancelled = false;
            auto        last = std::chrono::steady_clock::now ();

            try
            {
                versions.install (release, fetch, [&] (Phase phase, std::uint64_t done, std::uint64_t total)
                {
                    { const std::lock_guard lock (guard); install_state.phase = phase; install_state.done = done; install_state.total = std::max< std::uint64_t > (total, 1); }

                    if (const auto now = std::chrono::steady_clock::now (); now - last > std::chrono::milliseconds (50)) { last = now; wake (); }
                }, stop);
            }
            catch (const Cancelled & )              { cancelled = true; }
            catch (const std::exception & exception) { error = exception.what (); }

            { const std::lock_guard lock (guard); install_state.finished = true; install_state.cancelled = cancelled; install_state.error = error; }
            wake ();
        });
    }

    void Launcher_App::cancel_install () { install_worker.request_stop (); }

    void Launcher_App::remove_version (const engine::Version & version)
    {
        const std::string name = version.to_text ();

        switch (versions.remove (version))
        {
            case Removal::removed:  say (name + " is in the recycle bin.");                     break;
            case Removal::in_use:   say (name + " is open. Close it to remove it.", true);      break;
            case Removal::not_ours: say ("The launcher did not install that folder: it stays.", true); break;
            case Removal::failed:   say (name + " could not be removed.", true);                break;
        }

        refresh_engines ();
    }

    void Launcher_App::check_files (const engine::Version & version)
    {
        if (is_checking) return;

        is_checking = true;
        say ("Checking the files of " + version.to_text () + "...");

        check_worker = std::jthread ([this, version]
        {
            Checked result { .name = version.to_text (), .wrong = {} };

            for (const Installed & installed : versions.list ())
            {
                if (installed.version != version) continue;

                result.wrong = versions.check_files (installed);
            }

            { const std::lock_guard lock (guard); checked = std::move(result); }
            wake ();
        });
    }

    // ---- Each frame

    void Launcher_App::take_results ()
    {
        std::optional< Fetched >                answer;
        std::optional< std::vector< Scanned > > found;
        std::optional< Install_State >          ended;
        std::optional< Checked >                files_of;

        {
            const std::lock_guard lock (guard);

            answer.swap (fetched);
            found .swap (scanned);
            files_of.swap (checked);

            if (install_state.running && install_state.finished) { ended = install_state; install_state.running = false; }
        }

        if (files_of)
        {
            is_checking = false;

            const std::size_t wrong = files_of->wrong.size ();

            if (wrong == 0) say (files_of->name + ": all its files are as they were installed.");
            else say (files_of->name + (wrong == 1 ? " has a changed or missing file: " : " has " + std::to_string (wrong) + " changed or missing files, the first one ")
                      + files_of->wrong.front () + ". Remove it and install it again.", true);
        }

        if (answer)
        {
            is_fetching = false;

            const std::string when = releases_date ? " These versions are from " + (now_seconds () - releases_date < 86400 ? "today at " : say_date (releases_date) + " at ") + say_time (releases_date) + "." : "";

            if (Download_Result::Status(answer->status) == Download_Result::Status::done && keep_answer (local / "releases.json", answer->body))
            {
                releases       = *read_releases (answer->body);
                releases_date  = now_seconds ();
                releases_state = "";
            }
            else if (Download_Result::Status(answer->status) == Download_Result::Status::waits) releases_state = "GitHub asks to wait until " + say_time (answer->until) + "." + when;
            else if (releases_date)                                                             releases_state = "There is no connection." + when;
            else                                                                                releases_state = "GitHub could not be reached. Try again, or use a build of yours.";
        }

        if (found)
        {
            is_scanning = false;
            cards.clear ();

            for (Scanned & one : *found)
            {
                Picture picture;

                if (!one.info.picture.empty ())
                {
                    auto & kept = pictures[one.info.folder];

                    if (one.pixels)
                    {
                        if (kept.second.texture) glDeleteTextures (1, &kept.second.texture);
                        kept = { written_at (one.info.picture), make_texture (*one.pixels) };
                    }

                    picture = kept.second;
                }

                cards.push_back ({ std::move(one.info), picture });
            }

            if (std::exchange (scan_again, false)) scan_projects ();
        }

        if (ended)
        {
            refresh_engines ();

            if (ended->cancelled)          { opens_demo_after = false; }
            else if (!ended->error.empty ()) { opens_demo_after = false; say (ended->error, true); }
            else
            {
                say (ended->name + " is installed.");
                scan_projects ();

                if (std::exchange (opens_demo_after, false)) open_demo ();
            }
        }
    }

    void Launcher_App::draw (float screen_scale)
    {
        paints->begin_frame ();

        style.screen_scale = screen_scale;
        ui::set_style (themes.find (theme_name), style);
        ImGui::GetStyle ().ScrollbarSize = px (10.f);

        take_results ();

        const ImGuiViewport & screen = *ImGui::GetMainViewport ();
        const ImVec2          size   = screen.Size;

        ImGui::SetNextWindowPos  (screen.Pos);
        ImGui::SetNextWindowSize (size);
        ImGui::PushStyleVar      (ImGuiStyleVar_WindowPadding, { 0.f, 0.f });
        ImGui::PushStyleVar      (ImGuiStyleVar_WindowRounding, 0.f);
        ImGui::PushStyleVar      (ImGuiStyleVar_WindowBorderSize, 0.f);

        ImGui::Begin       ("##launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar (3);

        const ImVec2 corner = screen.Pos;

        if (shows_first_start ()) draw_first_start (corner, size);
        else
        {
            draw_bar (size.x);

            const float  top  = std::floor (px (62.f));
            const ImVec2 from (corner.x, corner.y + top), room (size.x, size.y - top);

            // A small window scrolls what does not fit.
            ImGui::SetCursorScreenPos (from);

            if (ImGui::BeginChild ("##page", room, ImGuiChildFlags_NavFlattened))
            {
                const ImVec2 start = ImGui::GetCursorScreenPos ();

                switch (page)
                {
                    case Page::projects: draw_projects    (start, room); break;
                    case Page::versions: draw_versions    (start, room); break;
                    case Page::create:   draw_new_project (start, room); break;
                }
            }

            ImGui::EndChild ();
        }

        draw_dialogs ();
        ImGui::End ();

        draw_notice (size);
    }

    void Launcher_App::draw_notice (const ImVec2 & screen)
    {
        if (notice.empty () || ImGui::GetTime () > notice_until) { notice.clear (); return; }

        ImDrawList & canvas = *ImGui::GetForegroundDrawList ();

        const float  room  = std::min (px (700.f), screen.x - px (80.f));
        const ImVec2 words = measure (15.f, notice, false, room);
        const ImVec2 size (words.x + px (66.f), words.y + px (26.f));
        const ImVec2 at = ImGui::GetMainViewport ()->Pos;
        const ImVec2 from (at.x + (screen.x - size.x) * 0.5f, at.y + screen.y - size.y - px (22.f));
        const ImVec2 to (from.x + size.x, from.y + size.y);

        canvas.AddRectFilled (from, to, ui::color (engine::mix_colors (ui::theme ().window, ui::theme ().raised, 0.8f)), px (12.f));
        canvas.AddRect (from, to, ui::color (notice_is_bad ? Tint::orange : Tint::teal), px (12.f), px (1.5f));

        ui::draw_icon (canvas, notice_is_bad ? Icon::warning : Icon::info, { from.x + px (18.f), from.y + (size.y - px (20.f)) * 0.5f }, px (20.f), ui::color (notice_is_bad ? Tint::orange : Tint::teal));
        text (canvas, { from.x + px (48.f), from.y + px (13.f) }, 15.f, ui::color (ui::theme ().text), notice, false, room, true);

        if (ImGui::IsMouseHoveringRect (from, to, false) && ImGui::IsMouseClicked (ImGuiMouseButton_Left)) notice.clear ();
    }

}
