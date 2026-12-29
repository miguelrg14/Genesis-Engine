// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "systems/Script_System.hpp"

#include "core/Input.hpp"
#include "core/Log.hpp"
#include "scene/Scene.hpp"
#include "scripting/Cs_Runtime.hpp"
#include "scripting/Lua_Runtime.hpp"
#include "scripting/Script_Component.hpp"

#include <algorithm>
#include <exception>
#include <utility>

namespace engine
{

    Script_System::Script_System
    (
        Registry & given_registry, Event_Bus & given_events, Input & given_input,
        Window * given_window, Resource_Manager * given_resources
    )
    :
        System   ("Script_System", Priority::scripts, given_registry),
        events   (given_events   ),
        input    (given_input    ),
        window   (given_window   ),
        resources(given_resources)
    {
        set_simulation (true);
    }

    void Script_System::execute (float delta_time)
    {
        // List first: running a script can add or remove Script_Components,
        // which may move the pool in memory.

        if (lua)
        {
            // A script asked for another scene: not while the scripts of this one were running.
            if (const auto next = lua->take_scene (); next && scene)
            {
                load (*next);
            }

            lua->advance (delta_time);
        }

        if (cs)
        {
            if (const auto next = cs->take_scene (); next && scene) load (*next);

            cs->advance (delta_time);
        }

        snapshot.clear ();

        registry.view< Script_Component >().each ([this] (Entity entity, Script_Component & )
        {
            snapshot.push_back (entity);
        });

        latecomers.clear ();

        // The view walks the pool backwards; reverse to run in creation order.
        std::reverse (snapshot.begin (), snapshot.end ());

        for (const Entity entity : snapshot)
        {
            // Index loop and fresh lookups: a script may bind more scripts or remove the component.
            for (std::size_t i = 0; ; ++i)
            {
                Script_Component * component = registry.try_get< Script_Component >(entity);

                if (!component || i >= component->scripts.size ()) break;

                Script * script = component->scripts[i].get ();

                if (!script) continue;

                prepare (*script, entity);

                script->on_update (delta_time);

                // After: a new version of a script can bring a LateUpdate.
                if (script->late && (latecomers.empty () || latecomers.back () != entity)) latecomers.push_back (entity);
            }
        }

        // Those that the game made or removed on the way are looked up again here too.
        // Only where one asked for it: going over every object again costs as much as the first time.
        for (const Entity entity : latecomers)
        {
            for (std::size_t i = 0; ; ++i)
            {
                Script_Component * component = registry.try_get< Script_Component >(entity);

                if (!component || i >= component->scripts.size ()) break;

                Script * script = component->scripts[i].get ();

                if (script && script->created) script->on_late_update (delta_time);
            }
        }

        destroy_requested ();
    }

    void Script_System::capture_mouse (bool wanted)
    {
        input.capture_mouse (wanted);
    }

    void Script_System::prepare (Script & script, Entity entity)
    {
        if (script.created) return;

        script.self              = entity;
        script.registry_pointer  = &registry;
        script.event_bus         = &events;
        script.input_pointer     = &input;
        script.window_pointer    = window;
        script.resources_pointer = resources;
        script.owner             = this;
        script.created           = true;
        script.on_create ();
    }

    void Script_System::finalize ()
    {
        destroy_requested ();

        // A copy: on_destroy can spawn something.
        std::vector< Entity > ending;

        registry.view< Script_Component >().each ([&ending] (Entity entity, Script_Component & ) { ending.push_back (entity); });

        for (const Entity entity : ending)
        {
            for (std::size_t i = 0; ; ++i)
            {
                Script_Component * component = registry.try_get< Script_Component >(entity);

                if (!component || i >= component->scripts.size ()) break;

                Script * script = component->scripts[i].get ();

                if (script && script->created)
                {
                    script->created = false;
                    script->on_destroy ();
                }
            }
        }

        destroy_requested ();

        if (cs) cs->stop ();
    }

    void Script_System::load (const std::string & path)
    {
        finalize ();

        try
        {
            scene->load (path);
        }
        catch (const std::exception & exception)
        {
            log_error ("Script: load_scene: %s", exception.what ());
        }
    }

    void Script_System::send (Entity entity, const std::string & message, std::span< const Script_Value > values)
    {
        // Looked up each time: what one does can move them.
        for (std::size_t i = 0; registry.valid (entity); ++i)
        {
            Script_Component * component = registry.try_get< Script_Component >(entity);

            if (!component || i >= component->scripts.size ()) return;

            if (Script * script = component->scripts[i].get ())
            {
                prepare (*script, entity);
                script->receive (message, values);
            }
        }
    }

    void Script_System::remove (Entity entity, const Script * wanted)
    {
        Script_Component * component = registry.try_get< Script_Component >(entity);

        for (std::size_t i = 0; component && i < component->scripts.size (); ++i)
        {
            Script * script = component->scripts[i].get ();

            if (script != wanted) continue;

            if (script->created)
            {
                script->created = false;
                script->on_destroy ();
            }

            component = registry.try_get< Script_Component >(entity);     // may have moved
            if (component && i < component->scripts.size ()) component->scripts.erase (component->scripts.begin () + std::ptrdiff_t(i));
            return;
        }
    }

    void Script_System::request_destroy (Entity entity)
    {
        if (std::find (to_destroy.begin (), to_destroy.end (), entity) == to_destroy.end ())
        {
            to_destroy.push_back (entity);
        }
    }

    void Script_System::destroy_requested ()
    {
        // on_destroy may request more destructions: keep going until none are left.

        while (!to_destroy.empty () || !later.empty ())
        {
            if (!later.empty ())
            {
                const std::vector< std::function< void () > > work = std::exchange (later, {});
                for (const std::function< void () > & each : work) each ();
                continue;
            }

            const Entity entity = to_destroy.back ();
            to_destroy.pop_back ();

            if (!registry.valid (entity)) continue;

            if (Script_Component * component = registry.try_get< Script_Component >(entity))
            {
                for (std::size_t i = 0; i < component->scripts.size (); ++i)
                {
                    Script * script = component->scripts[i].get ();

                    if (script && script->created)
                    {
                        script->created = false;
                        script->on_destroy ();
                    }

                    component = registry.try_get< Script_Component >(entity);     // may have moved
                    if (!component) break;
                }
            }

            if (registry.valid (entity)) destroy_branch (registry, entity);     // on_destroy may have done it
        }
    }

}
