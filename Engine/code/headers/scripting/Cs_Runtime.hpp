// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "scripting/Script_Value.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine
{

    class Audio;
    class Event_Bus;
    class Input;
    class Physics_System;
    class Registry;
    class Resource_Manager;
    class Scene;
    class Script_System;
    class Type_Registry;
    class Window;

    /// The scripts of a project that are C# files. It compiles them with the .NET SDK when they change and runs
    /// them. .NET is not loaded until the project has one. It has to live longer than the scripts that use it.
    class Cs_Runtime
    {
    public:

        /// What scripts reach. The last four can be null: then what needs them does nothing.
        struct Services
        {
            Registry            & registry;
            Event_Bus           & events;
            const Type_Registry & types;
            Scene               & scene;
            const Input         & input;
            Script_System       & scripts;
            Resource_Manager    * resources = nullptr;
            Physics_System      * physics   = nullptr;
            Audio               * audio     = nullptr;
            const Window        * window    = nullptr;
        };

        struct State;                                   // private to the sources of the engine

    private:

        std::unique_ptr< State > state;

        friend class Cs_Script;

    public:

        /// `engine_folder` is the one that has csharp/Genesis.Scripting.dll; empty: the one of this program.
        explicit Cs_Runtime (std::string assets_folder, std::filesystem::path engine_folder = {});
       ~Cs_Runtime ();

        Cs_Runtime (const Cs_Runtime & ) = delete;
        Cs_Runtime & operator = (const Cs_Runtime & ) = delete;

        void connect (const Services & services);

        /// The fields of the class of the file, compiling the first time. Empty if it cannot be used.
        const std::vector< Script_Field > & fields_of (const std::string & file);

        /// Why the file, as it is now, cannot be used, in plain words. Empty if it can.
        std::string problem_of (const std::string & file);

        /// Looks at the files and compiles in another thread when they have changed. The files of the scripts,
        /// after a new version of them has been loaded.
        std::vector< std::string > reload_changed ();

        /// Compiles what is pending and waits for it: before Play.
        void finish ();

        /// The time of the game goes on.
        void advance (float delta_time);

        /// The game has ended: coroutines, events, pending work and the clock are forgotten.
        void stop ();

        /// The scene that a script has asked to load, once.
        std::optional< std::string > take_scene ();

        /// Whether .NET has been asked for: not in a project without C#.
        bool has_started () const;

        /// Whether the project has C# and this computer does not have the .NET that it needs.
        bool is_missing_dotnet () const;

        /// "Compiling C#...", "C# ready", "3 errors in C#" or nothing.
        std::string get_status () const;

        /// Told the messages of the compilation before this one, which are no longer true.
        void set_forget (std::function< void (const std::vector< std::string > &) > forget);

        /// What one file of the project is costing.
        struct Cost
        {
            std::string file;
            std::size_t objects      = 0;               // that are running it
            float       milliseconds = 0.f;             // in the last frame, all of them together
        };

        std::vector< Cost > get_costs () const;
    };

}
