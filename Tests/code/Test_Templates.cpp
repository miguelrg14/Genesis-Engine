// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <launcher/Releases.hpp>
#include <launcher/Start_Menu.hpp>

#include <nlohmann/json.hpp>

// Without lua.hpp: it says extern "C", and the library is compiled as C++.
#include <lauxlib.h>
#include <lua.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

using namespace engine;

namespace
{

    /// The game of the repository: its assets are the ones of the engine, and templates/ is beside them.
    const fs::path game_folder = fs::path(__FILE__).parent_path () / ".." / ".." / "Game";

    struct Scratch
    {
        fs::path path = fs::temp_directory_path () / ("genesis_templates_" + std::to_string (std::chrono::steady_clock::now ().time_since_epoch ().count ()));

        Scratch () { fs::create_directories (path); }
       ~Scratch () { std::error_code error; fs::remove_all (path, error); }
    };

    std::string read (const fs::path & file)
    {
        std::ifstream in (file, std::ios::binary);
        return { std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >() };
    }

    /// Every text of a JSON that names a file of the assets is there.
    void check_files_of (const nlohmann::json & value, const fs::path & assets)
    {
        if (value.is_structured ()) { for (const auto & each : value) check_files_of (each, assets); return; }
        if (!value.is_string ()) return;

        const std::string text = value.get< std::string > ();

        for (const char * folder : { "animations/", "models/", "prefabs/", "scenes/", "scripts/", "sounds/", "textures/" })
        {
            if (text.starts_with (folder)) CHECK (fs::is_regular_file (assets / platform::from_utf8 (text)));
        }
    }

    bool throws (auto && function)
    {
        try { function (); return false; }
        catch (const std::exception & ) { return true; }
    }

}

TEST (every_template_loads_and_has_a_picture)
{
    const auto templates = list_templates (game_folder);

    CHECK (templates.size () == 5 && templates.front ().id == "empty" && templates[1].id == "orb-arena");

    Scratch scratch;

    for (const Project_Template & each : templates)
    {
        CHECK (!each.name.empty () && !each.text.empty ());
        CHECK (each.id == "empty" || fs::is_regular_file (each.picture));

        const fs::path folder = scratch.path / each.id;

        create_project (folder, "Mine", game_folder / "assets", each.id);

        const Project project = Project::load (folder);

        CHECK (project.name == "Mine" && fs::is_regular_file (folder / "assets" / platform::from_utf8 (project.first_scene)));

        for (const fs::directory_entry & entry : fs::recursive_directory_iterator (folder / "assets"))
        {
            const fs::path extension = entry.path ().extension ();

            if (extension == ".json") check_files_of (nlohmann::json::parse (read (entry.path ())), folder / "assets");

            if (extension != ".lua") continue;

            const std::string text = read (entry.path ());
            lua_State * const lua  = luaL_newstate ();

            CHECK (luaL_loadbuffer (lua, text.data (), text.size (), "script") == LUA_OK);
            lua_close (lua);
        }
    }
}

TEST (a_version_without_templates_has_the_two_of_always)
{
    Scratch scratch;

    const auto templates = list_templates (scratch.path);

    CHECK (templates.size () == 2 && templates[0].id == "empty" && templates[1].id == "orb-arena");
}

TEST (a_template_copies_the_shared_files_or_writes_nothing)
{
    Scratch scratch;

    const fs::path program = scratch.path / "program";

    fs::create_directories (program / "templates/mine/assets/scenes");
    fs::create_directories (program / "assets/sounds");

    std::ofstream (program / "templates/mine/project.json")           << R"({ "first_scene": "scenes/main.json" })";
    std::ofstream (program / "templates/mine/template.json")          << R"({ "name": "Mine", "files": ["sounds/a.wav"] })";
    std::ofstream (program / "templates/mine/assets/scenes/main.json") << "{}";

    CHECK (throws ([&] { create_project (scratch.path / "game", "G", program / "assets", "mine"); }));
    CHECK (!fs::exists (scratch.path / "game"));

    std::ofstream (program / "assets/sounds/a.wav") << "sound";

    create_project (scratch.path / "game", "G", program / "assets", "mine");

    CHECK (fs::exists (scratch.path / "game/assets/sounds/a.wav") && fs::exists (scratch.path / "game/assets/scenes/main.json"));

    // The identifier is a name: it does not lead anywhere else.
    CHECK (throws ([&] { create_project (scratch.path / "other", "G", program / "assets", "../templates/mine"); }));
}

TEST (only_a_newer_launcher_is_announced)
{
    using namespace launcher;

    std::vector< Release > releases (2);

    releases[0].version = *Version::from_text ("3.2.0-beta.1");
    releases[0].is_preview = releases[0].has_launcher = true;
    releases[1].version = *Version::from_text ("3.1.0");
    releases[1].has_launcher = true;

    const Version current = *Version::from_text ("3.0.0");

    CHECK (find_newer_launcher (releases, current, false) == &releases[1]);
    CHECK (find_newer_launcher (releases, current, true)  == &releases[0]);
    CHECK (!find_newer_launcher (releases, *Version::from_text ("3.1.0"), false));

    releases[1].has_launcher = false;
    CHECK (!find_newer_launcher (releases, current, false));
}

TEST (the_start_menu_entry_is_made_and_taken_away)
{
    using namespace launcher;

    Scratch scratch;

    // Never the real Start menu of who runs the tests.
    wchar_t    before[32768] {};
    const bool had = GetEnvironmentVariableW (L"GENESIS_USER", before, DWORD(std::size (before))) > 0;

    SetEnvironmentVariableW (L"GENESIS_USER", scratch.path.c_str ());

    CHECK (platform::get_start_menu_folder () == scratch.path / "Start Menu");

    if (platform::get_start_menu_folder () == scratch.path / "Start Menu")
    {
        const fs::path program = scratch.path / "Genesis_Launcher.exe", local = scratch.path / "Local";

        std::ofstream (program) << "program";

        CHECK (!has_start_menu ());
        CHECK (set_start_menu (true, program, local));
        CHECK (has_start_menu () && fs::is_regular_file (local / "Launcher/Genesis_Launcher.exe"));

        // Again, from the copy itself.
        CHECK (set_start_menu (true, local / "Launcher/Genesis_Launcher.exe", local));

        CHECK (set_start_menu (false, program, local));
        CHECK (!has_start_menu () && !fs::exists (local / "Launcher/Genesis_Launcher.exe") && fs::exists (program));
    }

    SetEnvironmentVariableW (L"GENESIS_USER", had ? before : nullptr);
}
