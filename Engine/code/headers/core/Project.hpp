// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Collision_Layers.hpp"
#include "Input_Map.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace engine
{

    /// A game: a folder with its assets and this description of it, `project.json`.
    struct Project
    {
        static constexpr const char * file_name = "project.json";

        std::string name        = "New game";
        std::string first_scene;                        // "scenes/arena.json": the one that is open at the start
        unsigned    width       = 1280;                 // of the window of the finished game
        unsigned    height      = 720;
        bool        maximized   = false;
        bool        vsync       = true;
        bool        captures_mouse = false;             // the game has the mouse from its start
        bool        is_exported = false;                // a finished game: it starts without the editor
        std::string engine;                             // version that wrote it; empty: before 3.0.0
        Input_Map   input;
        Collision_Layers layers;

        /// The keys that this version does not know, as JSON: they are written back.
        std::string unknown;

        std::string to_text   () const;

        /// Throws if the text is not a project. What is missing keeps its default value.
        static Project from_text (const std::string & text);

        /// From the project.json of a folder. A folder without it gives a project with its name.
        static Project load (const std::filesystem::path & folder);

        void save (const std::filesystem::path & folder) const;
    };

    /// The assets that come with the engine, beside the program.
    std::filesystem::path get_engine_assets ();

    /// A file of `shaders/`: the one of the project if it has it, or else the one of the engine.
    std::filesystem::path find_shader_file (const std::filesystem::path & project_assets, const std::filesystem::path & engine_assets, const std::string & file);

    /// Writes this version of the engine in the project.json of a folder, if it has one with another.
    void stamp_engine_version (const std::filesystem::path & folder);

    /// What a new project can start from.
    struct Project_Template
    {
        std::string           id;                       // "third-person": the folder in templates/
        std::string           name;
        std::string           text;                     // one line for its card
        std::filesystem::path picture;                  // empty if it has none
        int                   order = 100;
    };

    /// The ones of the engine of a folder, from templates/<id>/template.json. A version without
    /// that folder has "empty" and "orb-arena".
    std::vector< Project_Template > list_templates (const std::filesystem::path & engine_folder);

    /// Creates the folder of a new game. The template "empty" is an empty scene with the basic
    /// materials; "orb-arena", a copy of the demo that is in `engine_assets` and beside it. The
    /// others are folders of templates/: their project.json, their assets/ and the files of the
    /// engine that their template.json names.
    /// Throws if the folder already has something inside, or if there is no such template.
    void create_project (const std::filesystem::path & folder, const std::string & name, const std::filesystem::path & engine_assets,
                         const std::string & template_id = "empty");

    /// Writes a finished game in `destination`: the executable with the name of the game, the
    /// libraries next to it, and the assets. Throws if the folder has something that is not a
    /// game exported before, so nothing else is lost.
    void export_project (const Project & project, const std::filesystem::path & folder, const std::filesystem::path & executable, const std::filesystem::path & destination);

    /// A floor, a sun, a sky and a camera, as the text of a scene. Its floor has the material "plain".
    const char * get_default_scene ();

    /// The name without the characters that a file cannot have. Never empty.
    std::string to_file_name (const std::string & name);

}
