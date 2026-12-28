// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Paints.hpp"
#include "Theme_Library.hpp"
#include "Widgets.hpp"

#include <core/Project.hpp>
#include <core/User_Files.hpp>
#include <launcher/Open_Choice.hpp>
#include <launcher/Project_List.hpp>
#include <launcher/Releases.hpp>
#include <launcher/Versions.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace launcher_app
{

    namespace fs = std::filesystem;
    namespace ui = engine::ui;

    using namespace engine::launcher;
    using engine::Icon;
    using engine::Tint;

    enum class Page { projects, versions, create };

    /// A picture of a file or of the program, as a texture.
    struct Picture
    {
        std::uint32_t texture = 0;
        int           width   = 0;
        int           height  = 0;
    };

    /// Pixels read by a worker, still without a texture.
    struct Pixels
    {
        std::vector< std::uint8_t > rgba;
        int                         width  = 0;
        int                         height = 0;
    };

    Pixels  decode_picture (const std::vector< std::uint8_t > & bytes);
    Picture make_texture   (const Pixels & pixels);
    Picture load_resource_picture (const wchar_t * name);

    struct Card
    {
        Project_Info info;
        Picture      picture;
    };

    /// Where an engine is and what is shown of it; at the same place as its Engine_Ref.
    struct Engine_Home
    {
        fs::path      folder;
        std::int64_t  date = 0;
        std::uint64_t size = 0;
    };

    /// The pages of the launcher and what it does. Made after the context of ImGui and of OpenGL.
    class Launcher_App
    {
    public:

        engine::User_Files     files;                       // of the user: preferences, projects, launcher.json
        fs::path               local;                       // versions, backups and the kept answer
        fs::path               test_source;                 // --releases
        std::unique_ptr< engine::Paints > paints;
        engine::Theme_Library  themes;
        std::string            theme_name;
        engine::ui::Style_Options style;

        Versions               versions;
        Launcher_Settings      settings;
        Project_List           list;
        std::vector< std::string > recent;                  // of the editor

        std::vector< Card >        cards;                   // the visible ones, sorted
        std::vector< Engine_Ref >  engines;
        std::vector< Engine_Home > homes;
        std::vector< Release >     releases;
        std::string                releases_state;          // what to say over them; empty if all is well
        std::int64_t               releases_date = 0;
        std::int64_t               last_ask      = 0;

        Page        page       = Page::projects;
        char        search [128] {};
        bool        by_name    = false;
        std::string selected_release;                       // whose notes are shown
        bool        dismissed_first = false;

        // New project.
        int         chosen_template = 0;
        std::string new_name  = "My game";
        std::string new_where;
        std::string new_engine;

        // The templates of the chosen engine, and their pictures.
        std::vector< engine::Project_Template > templates;
        std::vector< Picture >                  template_pictures;
        std::string                             templates_of = "?";

        // What is said at the bottom for a while.
        std::string notice;
        bool        notice_is_bad = false;
        double      notice_until  = 0;

        // A project that asks before opening.
        std::optional< Open_Choice > question;
        std::string                  question_folder;

        std::optional< engine::Version > to_remove;

        bool        in_start_menu  = false;
        bool        is_checking    = false;
        bool        wants_minimize = false;
        bool        opens_demo_after = false;

        Picture arena, sunset;

        // ---- Shared with the workers, under `guard`.

        struct Install_State
        {
            bool          running   = false;
            bool          finished  = false;
            bool          cancelled = false;
            std::string   name;
            Phase         phase = Phase::downloading;
            std::uint64_t done  = 0;
            std::uint64_t total = 1;
            std::string   error;
        };

        struct Fetched
        {
            int          status = 0;                        // of Download_Result
            std::int64_t until  = 0;
            std::string  body;
        };

        struct Scanned
        {
            Project_Info          info;
            std::optional< Pixels > pixels;
        };

        /// The result of "Check the files".
        struct Checked
        {
            std::string                name;
            std::vector< std::string > wrong;
        };

        std::mutex                            guard;
        std::optional< Checked >              checked;
        Install_State                         install_state;
        std::optional< Fetched >              fetched;
        std::optional< std::vector< Scanned > > scanned;

        std::map< std::string, std::pair< std::int64_t, Picture > > pictures;      // of the projects, by folder

        bool is_fetching = false;
        bool is_scanning = false;
        bool scan_again  = false;

        std::jthread install_worker, fetch_worker, scan_worker, check_worker;

    public:

        explicit Launcher_App (fs::path releases_folder);
       ~Launcher_App ();

        /// One whole page. Between ImGui::NewFrame and ImGui::Render.
        void draw (float screen_scale);

        /// What the workers ended: also without drawing, so an install goes on while minimized.
        void take_results ();

        /// A test folder has local builds, which are previews.
        bool shows_previews () const { return settings.previews || !test_source.empty (); }

        bool is_busy () const { return install_state.running || is_fetching || is_scanning || is_checking; }

        void refresh_releases (bool asked);
        void refresh_engines  ();
        void scan_projects    ();
        void install          (const Release & release);
        void cancel_install   ();
        void open_project     (const std::string & folder);
        void open_with        (const std::string & folder, const std::string & engine);
        void add_folder       (const fs::path & folder);
        void add_build        ();
        void remove_version   (const engine::Version & version);
        void create_project   ();
        void read_templates   ();
        void check_files      (const engine::Version & version);
        void set_start_menu   (bool on);
        void open_demo        ();
        void say              (std::string text, bool bad = false);
        void save_settings    ();
        void save_list        ();

        const Engine_Ref *  default_engine () const;
        const Release *     release_of (const engine::Version & version) const;
        bool                shows_first_start () const;

    private:

        bool start_editor (const std::string & engine, const std::vector< std::string > & arguments);

        void draw_bar          (float width);
        void draw_projects     (const ImVec2 & from, const ImVec2 & size);
        void draw_versions     (const ImVec2 & from, const ImVec2 & size);
        void draw_new_project  (const ImVec2 & from, const ImVec2 & size);
        void draw_first_start  (const ImVec2 & from, const ImVec2 & size);
        void draw_dialogs      ();
        float draw_launcher_notice (float right, float top);
        void draw_notice       (const ImVec2 & screen);
    };

    // ---- Drawing, in pixels at 100 % through ui::px

    using ui::px;

    /// Text at a place. `size` is at 100 %. With `width`, cut with "..." or, with `wraps`, in several lines.
    /// Returns its size in pixels.
    ImVec2 text (ImDrawList & list, const ImVec2 & at, float size, ImU32 color, const std::string & what, bool bold = false, float width = 0.f, bool wraps = false);
    ImVec2 measure (float size, const std::string & what, bool bold = false, float wrap = 0.f);

    /// A picture that covers the rectangle, cut at the sides or at top and bottom.
    void draw_picture (ImDrawList & list, const Picture & picture, const ImVec2 & from, const ImVec2 & to, float round = 0.f, ImDrawFlags corners = 0, ImU32 tint = IM_COL32_WHITE);

    /// A sky and a floor of lines, for what has no picture.
    void draw_empty_scene (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float round, ImDrawFlags corners);

    /// A rounded label: returns its width.
    float chip (ImDrawList & list, const ImVec2 & at, const std::string & what, ImU32 ground, std::optional< Icon > icon = {}, Tint tint = Tint::blue);

    /// A rounded window of the paint around a plain one.
    void paint_frame (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float zoom, float round, const glm::vec3 & inside);

    /// The bar of paint: what is done is paint.
    void paint_bar (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float part);

    /// A big_button at a place. Zero sizes are its own.
    bool button_at (const ImVec2 & at, const char * label, Icon icon, Tint tint, ImVec2 size = {}, ui::Button_Kind kind = ui::Button_Kind::normal);

    /// The one of a big_button with that name.
    float button_width (const char * label);

    bool switch_at (const char * id, const ImVec2 & at, bool & value);

    /// The colour of cards and rows.
    glm::vec3 card_ground ();

    std::string say_age  (std::int64_t then);               // "3 days ago"
    std::string say_date (std::int64_t then, bool year = false);
    std::string say_time (std::int64_t then);               // "18:45"
    std::string say_size (std::uint64_t bytes);             // "6.9 MB"
    std::int64_t now_seconds ();
    std::int64_t seconds_of  (const std::string & iso_date);

}
