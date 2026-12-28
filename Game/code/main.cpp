// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Benchmark.hpp"
#include "Demo_Scene.hpp"

#include <Engine.hpp>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace
{

    /// The folder of the project: the one that is asked for, the working folder, or the one of the program.
    std::filesystem::path find_project (const std::string & asked)
    {
        if (!asked.empty ()) return engine::platform::from_utf8 (asked);

        const std::filesystem::path here = std::filesystem::current_path ();

        return std::filesystem::exists (here / engine::Project::file_name) ? here : engine::platform::get_executable ().parent_path ();
    }

    bool opens_anyway (const std::string & made_with)
    {
        const std::string text = "This project was made with Genesis Engine " + made_with + " and this is " + engine::get_engine_version ().to_text () + ".\n\n"
                                 "What the newer version added may be lost when saving. Make a copy of the project first.";

        const SDL_MessageBoxButtonData buttons[]
        {
            { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Cancel"      },
            { 0,                                                                                 1, "Open"        },
        };

        const SDL_MessageBoxData box { SDL_MESSAGEBOX_WARNING, nullptr, "Genesis Engine", text.c_str (), 2, buttons, nullptr };

        int chosen = 0;

        return SDL_ShowMessageBox (&box, &chosen) == 0 && chosen == 1;
    }

}

int main (int argument_count, char * arguments[])
{
    try
    {
        bool        measures = false;           // --benchmark: always with the same size
        bool        animates = false;           // --benchmark-animation: the same with animated foxes
        bool        plays    = false;           // --play: the game in the whole window, without the editor
        std::string folder;                     // --project <folder>
        std::string created;                    // --create <template>: the project of the folder is made first
        std::string name;                       // --name <name> of that project; without it, the one of the folder

        for (int i = 1; i < argument_count; ++i)
        {
            const std::string_view option = arguments[i];

            if      (option == "--benchmark") measures = true;
            else if (option == "--benchmark-animation") measures = animates = true;
            else if (option == "--play")      plays    = true;
            else if (option == "--project" && i + 1 < argument_count) folder = arguments[++i];
            else if (option == "--create"  && i + 1 < argument_count) created = arguments[++i];
            else if (option == "--name"    && i + 1 < argument_count) name    = arguments[++i];
        }

        if (!created.empty ())
        {
            if (folder.empty ()) throw std::runtime_error ("--create needs --project <folder>");

            const std::filesystem::path place = std::filesystem::absolute (engine::platform::from_utf8 (folder)).lexically_normal ();

            if (name.empty ()) name = engine::platform::to_utf8 (place.has_filename () ? place.filename () : place.parent_path ().filename ());

            engine::create_project (place, name, engine::get_engine_assets (), created);
        }

        std::filesystem::current_path (find_project (folder));

        const engine::Project project = engine::Project::load (".");

        // Saving with this version would lose what the newer one added: it asks before opening.
        if (!project.is_exported && !measures && engine::is_newer_than_engine (project.engine) && !opens_anyway (project.engine)) return 0;

        engine::Window::Settings settings { .title = project.name, .width = 1600, .height = 900, .maximized = true };

        if (project.is_exported || plays)
        {
            settings.width     = project.width;
            settings.height    = project.height;
            settings.maximized = project.maximized;
            settings.vsync     = project.vsync;
        }

        if (measures) { settings.width = 1280; settings.height = 720; settings.maximized = false; settings.exact_size = true; }

        engine::Application application (settings, project);

        Demo_Scene scene (application);

        if (measures) application.get_workspace ().set_records_recent (false);

        application.get_kernel ().add (scene);

        std::optional< Benchmark > benchmark;

        if      (measures) application.get_kernel ().add (benchmark.emplace (application, animates));
        else if (plays || project.is_exported) application.get_debug_ui ().set_visible (false);
        else             application.get_editor ().start_stopped ();

        application.run ();
    }
    catch (const std::exception & exception)
    {
        engine::log_error ("%s", exception.what ());
        SDL_ShowSimpleMessageBox (SDL_MESSAGEBOX_ERROR, "Genesis Engine", exception.what (), nullptr);
        return 1;
    }

    return 0;
}
