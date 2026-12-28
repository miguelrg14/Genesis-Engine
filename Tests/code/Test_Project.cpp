// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <core/Input_Map.hpp>
#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <core/Version.hpp>
#include <editor/Project_Picture.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using namespace engine;

namespace
{

    /// A folder of its own for each test, which goes away with it.
    struct Temporary_Folder
    {
        fs::path path = fs::temp_directory_path () / ("genesis_test_" + std::to_string (std::chrono::steady_clock::now ().time_since_epoch ().count ()));

        Temporary_Folder () { fs::create_directories (path); }
       ~Temporary_Folder () { std::error_code error; fs::remove_all (path, error); }
    };

    void write (const fs::path & path, const char * text)
    {
        fs::create_directories (path.parent_path ());
        std::ofstream (path) << text;
    }

    /// A project, and a folder with something that looks like the program.
    void make_game (const fs::path & root)
    {
        write (root / "engine/shaders/lit.vert", "shader");
        write (root / "bin/Editor.exe",          "program");
        write (root / "bin/SDL2.dll",            "library");
        write (root / "bin/licenses/sdl.txt",    "license");

        create_project (root / "game", "My: game", root / "engine");
    }

    template< typename Function >
    bool throws (Function && function)
    {
        try { function (); } catch (const std::exception & ) { return true; }
        return false;
    }

}

TEST (bindings_go_to_text_and_back)
{
    for (const char * text : { "key:W", "key:Space", "key:Left Shift", "mouse:left", "mouse:right", "pad:a", "pad:start", "stick:left", "trigger:right" })
    {
        const auto binding = Binding::from_text (text);

        CHECK (binding.has_value ());
        CHECK (binding && binding->to_text () == text);
    }

    for (const char * text : { "", "W", "key:", "key:Nothing", "mouse:fourth", "pad:z", "stick:up", "wheel:left" }) CHECK (!Binding::from_text (text));
}

TEST (an_action_is_found_by_name_and_warns_of_conflicts)
{
    Input_Map map;

    map.add ("jump").press.push_back (*Binding::from_text ("key:Space"));
    map.add ("move", true).up.push_back (*Binding::from_text ("key:W"));

    CHECK (&map.add ("jump") == map.find ("jump"));                 // not twice
    CHECK (map.get_actions ().size () == 2);
    CHECK (map.find ("fly") == nullptr);

    CHECK (map.find_conflicts (*Binding::from_text ("key:W"),     "jump").size () == 1);
    CHECK (map.find_conflicts (*Binding::from_text ("key:Space"), "jump").empty ());
}

TEST (a_project_goes_to_text_and_back)
{
    Project project;
    project.name        = "Ñandú \"3\"";
    project.first_scene = "scenes/one.json";
    project.width       = 1920;
    project.vsync       = false;

    project.input.add ("jump").press        = { *Binding::from_text ("key:Space"), *Binding::from_text ("pad:a") };
    project.input.add ("move", true).sticks = { *Binding::from_text ("stick:left") };

    const Project copy = Project::from_text (project.to_text ());

    CHECK (copy.name        == project.name);
    CHECK (copy.first_scene == project.first_scene);
    CHECK (copy.width       == 1920u);
    CHECK (!copy.vsync && !copy.is_exported);
    CHECK (copy.to_text ()  == project.to_text ());
    CHECK (copy.input.find ("move")->is_direction);
}

TEST (the_project_keeps_if_it_captures_the_mouse)
{
    Project project;
    project.captures_mouse = true;

    CHECK (Project::from_text (project.to_text ()).captures_mouse);
}

TEST (an_old_project_does_not_capture_the_mouse)
{
    CHECK (!Project::from_text (R"({ "window": { "width": 800 } })").captures_mouse);
}

TEST (a_project_with_mistakes_keeps_the_rest)
{
    const Project project = Project::from_text (R"({ "window": { "width": -5 }, "actions": { "jump": ["key:Space", "key:Nope"] } })");

    CHECK (project.width >= 320u);
    CHECK (project.input.find ("jump")->press.size () == 1);

    CHECK (throws ([] { Project::from_text ("[]"); }));
    CHECK (throws ([] { Project::from_text ("{ \"name\": "); }));
}

TEST (file_names_have_no_forbidden_characters)
{
    CHECK (to_file_name ("My: game?")  == "My_ game_");
    CHECK (to_file_name ("../outside") == ".._outside");
    CHECK (to_file_name ("dots...  ")  == "dots");
    CHECK (to_file_name ("...")        == "Game");
    CHECK (to_file_name ("")           == "Game");
}

TEST (a_new_project_has_what_it_needs)
{
    Temporary_Folder folder;
    make_game (folder.path);

    const Project project = Project::load (folder.path / "game");

    CHECK (project.name == "My: game");
    CHECK (fs::exists (folder.path / "game/assets" / project.first_scene));
    CHECK (fs::is_directory (folder.path / "game/assets/shaders") && fs::is_empty (folder.path / "game/assets/shaders"));
    CHECK (project.engine == get_engine_version ().to_text ());
    CHECK (fs::exists (folder.path / "game/assets/materials.json"));
    CHECK (project.input.find ("jump") && project.input.find ("move"));

    // Not over something that exists.
    CHECK (throws ([&] { create_project (folder.path / "game", "Other", folder.path / "engine"); }));
}

TEST (a_built_game_is_complete_and_starts_without_the_editor)
{
    Temporary_Folder folder;
    make_game (folder.path);

    const fs::path game = folder.path / "game", built = folder.path / "built", program = folder.path / "bin/Editor.exe";
    const Project  project = Project::load (game);

    export_project (project, game, program, built);

    CHECK (fs::exists (built / "My_ game.exe"));
    CHECK (fs::exists (built / "SDL2.dll"));
    CHECK (fs::exists (built / "licenses/sdl.txt"));
    CHECK (fs::exists (built / "assets/scenes/main.json"));
    CHECK (Project::load (built).is_exported);
    CHECK (!Project::load (game).is_exported);

    // Building again leaves nothing from before.
    write (built / "assets/old.txt", "old");
    export_project (project, game, program, built);
    CHECK (!fs::exists (built / "assets/old.txt"));
}

TEST (building_a_game_never_writes_over_other_files)
{
    Temporary_Folder folder;
    make_game (folder.path);

    const fs::path game = folder.path / "game", program = folder.path / "bin/Editor.exe";
    Project        project = Project::load (game);

    write (folder.path / "photos/one.txt", "mine");

    CHECK (throws ([&] { export_project (project, game, program, folder.path / "photos"); }));
    CHECK (fs::exists (folder.path / "photos/one.txt"));

    CHECK (throws ([&] { export_project (project, game, program, game); }));
    CHECK (throws ([&] { export_project (project, game, program, folder.path); }));
    CHECK (throws ([&] { export_project (project, game, program, game / "assets/built"); }));
    CHECK (fs::exists (game / "assets/scenes/main.json"));

    project.first_scene = "scenes/none.json";
    CHECK (throws ([&] { export_project (project, game, program, folder.path / "built"); }));
    CHECK (!fs::exists (folder.path / "built"));
}

TEST (versions_are_read_and_sorted)
{
    const char * const sorted[] { "0.9.9", "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta.2", "1.0.0-beta.10", "1.0.0-dev",
                                  "1.0.0-rc.1", "1.0.0", "1.0.1", "1.2.0", "3.0.0-dev", "3.0.0", "10.0.0" };

    for (std::size_t i = 0; i < std::size (sorted); ++i)
    {
        const auto version = Version::from_text (sorted[i]);

        CHECK (version && version->to_text () == sorted[i]);

        for (std::size_t j = 0; j < std::size (sorted); ++j) CHECK ((*version < Version::from_text (sorted[j]).value ()) == (i < j));
    }

    CHECK (Version::from_text ("v3.0.0") == Version::from_text ("3.0.0"));
    CHECK (is_newer_than_engine ("999.0.0") && !is_newer_than_engine ("0.1.0") && !is_newer_than_engine (""));
    CHECK (!is_newer_than_engine (get_engine_version ().to_text ()));
}

TEST (a_tag_that_is_not_a_version_is_refused)
{
    for (const char * text : { "", "v", "v3", "3.0", "3.0.0.0", "3.0.0-", "3.0.0-..", "3.0.0-a..b", "3.0.0/..", "3.0.0-a/b", " 3.0.0", "3.0.0 ",
                               "3..0", "3.0.x", "-1.0.0", "99999999999.0.0", "vv3.0.0" })
    {
        CHECK (!Version::from_text (text));
    }
}

TEST (unknown_keys_of_a_project_are_saved_again)
{
    const std::string text = R"({ "name": "New", "later": { "list": [1, 2] }, "engine": "9.0.0", "window": { "width": 800, "monitor": 2 } })";

    const Project     project = Project::from_text (text);
    const std::string saved   = project.to_text ();
    const Project     again   = Project::from_text (saved);

    CHECK (project.engine == "9.0.0" && again.width == 800u);
    CHECK (saved.find ("\"later\"") != std::string::npos && saved.find ("\"monitor\": 2") != std::string::npos);
    CHECK (again.to_text () == saved);
}

TEST (an_old_project_is_saved_as_it_was)
{
    const std::string saved = Project::from_text (R"({ "name": "Old" })").to_text ();

    CHECK (saved.find ("engine") == std::string::npos);
    CHECK (Project::from_text (saved).to_text () == saved);
}

TEST (saving_stamps_the_version_of_the_engine)
{
    Temporary_Folder folder;

    stamp_engine_version (folder.path);                                     // without a project.json nothing is made
    CHECK (fs::is_empty (folder.path));

    write (folder.path / "project.json", R"({ "name": "Old", "later": 7 })");
    stamp_engine_version (folder.path);

    const Project project = Project::load (folder.path);
    CHECK (project.name == "Old" && project.engine == get_engine_version ().to_text () && project.unknown.find ("later") != std::string::npos);
}

TEST (a_project_without_shaders_uses_the_ones_of_the_engine)
{
    Temporary_Folder folder;

    const fs::path own = folder.path / "game/assets", engine = folder.path / "program/assets";

    write (engine / "shaders/lit.vert", "of the engine");
    write (engine / "shaders/lit.frag", "of the engine");

    CHECK (find_shader_file (own, engine, "lit.vert") == engine / "shaders/lit.vert");

    write (own / "shaders/lit.frag", "of the project");

    CHECK (find_shader_file (own, engine, "lit.frag") == own / "shaders/lit.frag");
    CHECK (find_shader_file (own, engine, "lit.vert") == engine / "shaders/lit.vert");
}

TEST (a_game_exported_from_it_has_them)
{
    Temporary_Folder folder;
    make_game (folder.path);

    const fs::path game = folder.path / "game", built = folder.path / "built", program = folder.path / "bin/Editor.exe";

    write (folder.path / "bin/assets/shaders/lit.vert", "of the engine");
    write (folder.path / "bin/assets/shaders/lit.frag", "of the engine");
    write (game / "assets/shaders/lit.frag",            "of the project");

    export_project (Project::load (game), game, program, built);

    const auto read = [] (const fs::path & path) { std::ifstream file (path); std::string text; std::getline (file, text); return text; };

    CHECK (read (built / "assets/shaders/lit.vert") == "of the engine");
    CHECK (read (built / "assets/shaders/lit.frag") == "of the project");
}

TEST (the_demo_template_is_a_copy_without_its_shaders)
{
    Temporary_Folder folder;

    const fs::path program = folder.path / "program", game = folder.path / "game";

    write (program / "project.json",              R"({ "name": "Demo", "first_scene": "scenes/arena.json", "exported": true })");
    write (program / "assets/scenes/arena.json",  "{}");
    write (program / "assets/shaders/lit.vert",   "shader");

    create_project (game, "Mine", program / "assets", "orb-arena");

    const Project project = Project::load (game);

    CHECK (project.name == "Mine" && project.first_scene == "scenes/arena.json" && !project.is_exported);
    CHECK (project.engine == get_engine_version ().to_text ());
    CHECK (fs::exists (game / "assets/scenes/arena.json") && !fs::exists (game / "assets/shaders/lit.vert"));

    CHECK (throws ([&] { create_project (folder.path / "other", "Mine", program / "assets", "no-such"); }));
    CHECK (!fs::exists (folder.path / "other"));
}

TEST (the_picture_of_a_project_is_a_bmp_of_the_middle_of_the_image)
{
    // 4 x 1: red, then two green, then blue. Its middle at 16:9 is only the second pixel.
    const std::vector< std::uint8_t > image { 255,0,0,255,  0,255,0,255,  0,255,0,255,  0,0,255,255 };

    const std::vector< std::uint8_t > picture = make_picture (image, 4, 1);

    CHECK (picture.size () == 54u + std::size_t(picture_width) * picture_height * 3);
    CHECK (picture[0] == 'B' && picture[1] == 'M' && picture[28] == 24);
    CHECK (picture[54] == 0 && picture[55] == 255 && picture[56] == 0);
    CHECK (picture[picture.size () - 2] == 255);
    CHECK (make_picture (image, 0, 0).empty ());
}
