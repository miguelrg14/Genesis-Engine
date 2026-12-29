// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "ecs/Registry.hpp"
#include "events/Event_Bus.hpp"
#include "scripting/Script_Value.hpp"

#include <glm/vec3.hpp>

#include <span>
#include <string>
#include <vector>

namespace engine
{

    class Input;
    class Physics_System;
    class Resource_Manager;
    class Scene;
    class Script_System;
    class Window;

    /// Base class of gameplay logic written in C++ and attached to an entity
    /// through a Script_Component. Override the callbacks you need:
    ///
    ///     class Spinner : public Script
    ///     {
    ///         void on_update (float dt) override
    ///         {
    ///             get< Transform >().position.y += dt;
    ///         }
    ///     };
    ///
    ///     registry.add< Script_Component >(entity).bind< Spinner >();
    ///
    /// - on_create runs once, the first frame the script is updated.
    /// - on_update runs every frame (Script_System, priority 20).
    /// - on_destroy runs when the entity is destroyed with destroy(), or when the game ends.
    ///
    /// Subscriptions made with subscribe() are cancelled when the script is deleted.
    class Script
    {
        friend class Script_System;

        Entity             self             = null_entity;
        Registry         * registry_pointer = nullptr;
        Event_Bus        * event_bus        = nullptr;
        const Input      * input_pointer    = nullptr;
        Window           * window_pointer   = nullptr;
        Resource_Manager * resources_pointer= nullptr;
        Script_System    * owner            = nullptr;
        bool               created          = false;

        std::vector< Subscription > subscriptions;

    public:

        Script () = default;
        virtual ~Script ();

        Script (const Script & ) = delete;
        Script & operator = (const Script & ) = delete;

    public:

        virtual void on_create  ()                 {}
        virtual void on_update  (float delta_time) { (void)delta_time; }
        virtual void on_destroy ()                 {}

        /// After the on_update of every script. The base one says that there is nothing to call again:
        /// one that overrides it does not call it.
        virtual void on_late_update (float delta_time) { (void)delta_time; late = false; }

        /// A message by name, from a script or from C++: send ("Open", 3). Who does not expect it does nothing.
        virtual void receive (const std::string & name, std::span< const Script_Value > values) { (void)name; (void)values; }

        /// Why it cannot run or has stopped, in plain words. Empty if it is fine.
        virtual std::string get_problem () { return {}; }

        /// The file it comes from, "scripts/door.lua". Empty for the ones written in C++.
        virtual const std::string & get_file () const;

    protected:

        bool late = true;                       // whether on_late_update is worth calling

        Entity             entity    () const { return self; }
        Registry         & registry  () const { return *registry_pointer;  }
        Event_Bus        & events    () const { return *event_bus;         }
        const Input      & input     () const { return *input_pointer;     }

        /// Null when the engine runs without a window (unit tests).
        Window           * window    () const { return window_pointer;     }
        Resource_Manager * resources () const { return resources_pointer;  }

        template< typename T > T  & get     () const { return registry ().get     < T >(self); }
        template< typename T > T  * try_get () const { return registry ().try_get < T >(self); }
        template< typename T > bool has     () const { return registry ().has     < T >(self); }

        template< typename T >
        void publish (T event) const { events ().publish (std::move(event)); }

        /// Rays, shapes, pushes and speeds. Null when the engine runs without it (unit tests).
        Physics_System * physics () const;

        /// Subscribes for as long as this script lives.
        template< typename T, typename Function >
        void subscribe (Function && function)
        {
            subscriptions.push_back (events ().template subscribe< T >(std::forward< Function >(function)));
        }

        /// Adds a copy of a prefab ("prefabs/orb.json") and returns its root, marked as
        /// Transient so it is not saved with the scene. null_entity without a scene (unit tests).
        Entity spawn (const std::string & prefab) const;

        /// Plays a sound once ("sounds/jump.wav"), the same in both ears.
        void play_sound    (const std::string & path, float volume = 1.f, float pitch = 1.f) const;

        /// The same, heard from a point of the world.
        void play_sound_at (const std::string & path, const glm::vec3 & position, float volume = 1.f, float pitch = 1.f) const;

        /// Takes the mouse for the game, or lets it go (see Input::capture_mouse).
        void capture_mouse (bool wanted) const;

        /// Destroys an entity (this one by default) at the end of the script pass,
        /// after calling on_destroy on its scripts. Safe to call from on_update.
        void destroy (Entity target = null_entity) const;
    };

}
