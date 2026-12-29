// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "System.hpp"
#include "events/Event_Bus.hpp"
#include "scripting/Script_Value.hpp"

#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace engine
{

    class Audio;
    class Cs_Runtime;
    class Input;
    class Lua_Runtime;
    class Resource_Manager;
    class Physics_System;
    class Scene;
    class Window;

    /// Runs every Script of every Script_Component: on_create the first time,
    /// then on_update each frame and, after all of them, on_late_update.
    ///
    /// The entities are listed before running any script, so scripts may create
    /// entities and bind scripts (they start next frame) or destroy entities
    /// through Script::destroy (applied at the end of the pass).
    class Script_System final : public System
    {
        friend class Script;

        Event_Bus        & events;
        Input            & input;
        Window           * window;
        Resource_Manager * resources;
        Scene            * scene = nullptr;
        Audio            * audio = nullptr;
        Physics_System   * physics = nullptr;
        Lua_Runtime      * lua = nullptr;
        Cs_Runtime       * cs  = nullptr;

        std::vector< Entity > snapshot;
        std::vector< Entity > to_destroy;
        std::vector< Entity > latecomers;           // those with a script for on_late_update
        std::vector< std::function< void () > > later;

    public:

        Script_System (Registry & registry, Event_Bus & events, Input & input,
                       Window * window = nullptr, Resource_Manager * resources = nullptr);

        /// Lets scripts spawn prefabs.
        void set_scene (Scene & given_scene) { scene = &given_scene; }

        /// Lets scripts play sounds.
        void set_audio (Audio & given_audio) { audio = &given_audio; }

        /// Lets scripts ask what is around and push bodies.
        void set_physics (Physics_System & given_physics) { physics = &given_physics; }
        void set_lua     (Lua_Runtime      & given_lua    ) { lua     = &given_lua;     }
        void set_cs      (Cs_Runtime       & given_cs     ) { cs      = &given_cs;      }

        /// Gives a script what it needs and calls its on_create, if it has not been done.
        void prepare (Script & script, Entity entity);

        /// What Script::capture_mouse and the one of Lua do.
        void capture_mouse (bool wanted);

        /// The object and what is under it go away at the end of the pass.
        void request_destroy (Entity entity);

        /// Script::receive of every script of the object, after its on_create.
        void send (Entity entity, const std::string & message, std::span< const Script_Value > values);

        /// Runs at the end of the pass, before what has to be destroyed.
        void request_later (std::function< void () > work) { later.push_back (std::move(work)); }

        /// Takes a script off its object, after its on_destroy. Not while it is running.
        void remove (Entity entity, const Script * script);

        void execute  (float delta_time) override;

        /// Calls on_destroy on every created script (the game is ending).
        void finalize () override;

    private:

        void destroy_requested ();
        void load              (const std::string & path);
    };

}
