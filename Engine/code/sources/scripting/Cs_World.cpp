// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// What C# scripts do with the rest of the engine: input, physics, sound, animation, events, messages and
// the other scripts.

#include "Cs_Table.hpp"

#include "audio/Audio.hpp"
#include "components/Animator.hpp"
#include "components/Name.hpp"
#include "core/Input.hpp"
#include "core/Platform.hpp"
#include "core/Window.hpp"
#include "resources/Resource_Manager.hpp"
#include "scene/Scene.hpp"
#include "scripting/Cs_Script.hpp"
#include "scripting/Script_Component.hpp"
#include "systems/Physics_System.hpp"
#include "systems/Script_System.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <stdexcept>

namespace engine
{

    namespace
    {

        std::string text_of (const char * text, int size) { return std::string(text, std::size_t(size)); }

        Entity living (Entity entity)
        {
            if (!cs_registry ().valid (entity)) throw std::runtime_error ("this object does not exist any more");
            return entity;
        }

        // --------------------------------------------------------------------
        // Input. `what` is 0 held, 1 pressed in this frame and 2 released.

        int input_action (const char * name, int size, int what)
        {
            const Input * input = cs_state ().input;
            if (!input) return 0;

            const std::string action = text_of (name, size);

            return (what == 0 ? input->is_down (action) : what == 1 ? input->was_pressed (action) : input->was_released (action)) ? 1 : 0;
        }

        int input_direction (const char * name, int size, glm::vec2 * direction)
        {
            const Input * input = cs_state ().input;

            *direction = input ? input->get_direction (text_of (name, size)) : glm::vec2(0.f);
            return 0;
        }

        int input_key (int scancode, int what)
        {
            const Input * input = cs_state ().input;
            if (!input || scancode < 0 || scancode >= SDL_NUM_SCANCODES) return 0;

            const Key key = Key(scancode);

            return (what == 0 ? input->is_key_down (key) : what == 1 ? input->was_key_pressed (key) : input->was_key_released (key)) ? 1 : 0;
        }

        /// The buttons of Unity: 0 left, 1 right, 2 middle.
        int input_button (int button, int what)
        {
            const Input * input = cs_state ().input;
            if (!input || button < 0 || button > 2) return 0;

            const Mouse_Button which = button == 0 ? Mouse_Button::left : button == 1 ? Mouse_Button::right : Mouse_Button::middle;

            return (what == 0 ? input->is_mouse_down (which) : what == 1 ? input->was_mouse_pressed (which) : input->was_mouse_released (which)) ? 1 : 0;
        }

        int input_mouse (Cs_Mouse * mouse)
        {
            const Cs_Runtime::State & state = cs_state ();

            *mouse = {};
            if (state.window) mouse->screen = { float(state.window->get_width ()), float(state.window->get_height ()) };
            if (!state.input) return 0;

            mouse->position = glm::vec2(state.input->get_mouse_position ());
            mouse->delta    = glm::vec2(state.input->get_mouse_delta ());
            mouse->wheel    = state.input->get_mouse_wheel ();
            mouse->menu     = state.input->is_menu_open () ? 1 : 0;
            mouse->captured = state.input->wants_mouse () ? 1 : 0;
            return 0;
        }

        int capture_mouse (int wanted)
        {
            if (Script_System * scripts = cs_state ().scripts) scripts->capture_mouse (wanted != 0);
            return 0;
        }

        // --------------------------------------------------------------------
        // Physics

        /// 4: nothing was hit.
        int cast_ray (const glm::vec3 * from, const glm::vec3 * direction, float distance, Entity ignored, Cs_Hit * hit)
        {
            Physics_System * physics = cs_state ().physics;

            if (glm::dot (*direction, *direction) == 0.f) throw std::runtime_error ("the direction of a ray cannot be zero");
            if (!physics) return 4;

            Query_Filter filter;
            filter.ignored = ignored;

            const auto found = physics->raycast ({ *from, glm::normalize (*direction) }, std::min (distance, 1000000.f), filter);
            if (!found) return 4;

            *hit = { found->entity, found->distance, found->point, found->normal };
            return 0;
        }

        int overlap (const glm::vec3 * center, float radius, Entity * out, int capacity, int * count)
        {
            Physics_System * physics = cs_state ().physics;

            const std::vector< Entity > found = physics ? physics->overlap (Query_Shape::sphere (radius), *center) : std::vector< Entity >{};

            *count = int(found.size ());
            std::copy_n (found.begin (), std::min< std::size_t > (found.size (), std::size_t(capacity)), out);
            return 0;
        }

        /// `what`: 0 the speed, 1 the turn.
        int get_body (Entity body, int what, glm::vec3 * value)
        {
            if (!cs_registry ().valid (body)) return 1;

            const Physics_System * physics = cs_state ().physics;

            *value = !physics ? glm::vec3(0.f) : what == 0 ? physics->get_velocity (body) : physics->get_turn (body);
            return 0;
        }

        int set_body (Entity body, int what, const glm::vec3 * value)
        {
            if (!cs_registry ().valid (body)) return 1;

            if (Physics_System * physics = cs_state ().physics)
            {
                if (what == 0) physics->set_velocity (body, *value);
                else           physics->set_turn     (body, *value);
            }

            return 0;
        }

        int push (Entity body, const glm::vec3 * impulse, const glm::vec3 * point)
        {
            if (!cs_registry ().valid (body)) return 1;

            if (Physics_System * physics = cs_state ().physics)
            {
                physics->push (body, *impulse, point ? std::optional< glm::vec3 >(*point) : std::nullopt);
            }

            return 0;
        }

        // --------------------------------------------------------------------
        // Sound

        int play_sound (const char * path, int size, const glm::vec3 * at, float volume, float pitch)
        {
            const Cs_Runtime::State & state = cs_state ();
            const std::string         file  = text_of (path, size);

            std::error_code error;

            if (file.find ("..") != std::string::npos || !std::filesystem::is_regular_file (platform::from_utf8 (state.assets + file), error))
            {
                throw std::runtime_error ("there is no sound '" + file + "'");
            }

            if (!state.audio || !state.resources) return 0;

            Mixer::Settings settings { .volume = volume, .pitch = pitch };
            settings.in_world = at != nullptr;
            if (at) settings.position = *at;

            state.audio->play (state.resources->sound (file), settings);
            return 0;
        }

        /// Writes `volume` if it is not negative, and leaves in it the one there is.
        int sound_volume (float * volume)
        {
            Audio * audio = cs_state ().audio;

            if (audio && *volume >= 0.f) audio->set_volume (std::min (*volume, 1.f));
            if (audio) *volume = audio->get_volume ();
            return 0;
        }

        // --------------------------------------------------------------------
        // Animation, as in Lua: the object or the first under it that has an Animator

        struct Animated { Animator & animator; std::string name; };

        Animated animated (Entity entity)
        {
            Registry & registry = cs_registry ();

            living (entity);

            const Name * const found = registry.try_get< Name >(entity);
            const std::string  name  = found ? found->value : "the object";

            if (Animator * own = registry.try_get< Animator >(entity)) return { *own, name };

            for (const Entity each : everything_under (registry, entity))
            {
                if (Animator * animator = registry.try_get< Animator >(each)) return { *animator, name };
            }

            throw std::runtime_error (name + " has no Animator, nor anything under it");
        }

        const Animation_Graph & graph_of (const Animated & target)
        {
            const auto & graph = target.animator.graph;

            if (graph && !graph->problem.empty ()) throw std::runtime_error ("the animation of " + target.name + " could not be read. " + graph->problem);
            if (!graph)                            throw std::runtime_error (target.name + " has no animation graph: give one to its Animator");

            return *graph;
        }

        /// What the player says of a name, with whose it is.
        template< typename Function >
        auto of (const Animated & target, Function && function)
        {
            try                                      { return function (); }
            catch (const std::runtime_error & error) { throw std::runtime_error ("the animation of " + target.name + " has " + error.what ()); }
        }

        int anim_set (Entity entity, const char * name, int size, float value, int is_trigger)
        {
            const Animated          target    = animated (entity);
            const std::string       parameter = text_of (name, size);
            const Animation_Graph & graph     = graph_of (target);

            auto kind = Animation_Graph::Kind::number;
            for (const Animation_Graph::Parameter & each : graph.parameters) if (each.name == parameter) kind = each.kind;

            if (is_trigger && kind != Animation_Graph::Kind::trigger) throw std::runtime_error ("'" + parameter + "' is not a trigger of the animation of " + target.name);
            if (!is_trigger && kind == Animation_Graph::Kind::trigger) throw std::runtime_error ("'" + parameter + "' is a trigger: use SetTrigger");

            of (target, [&] { target.animator.player.set (graph, parameter, value); });
            return 0;
        }

        int anim_get (Entity entity, const char * name, int size, float * value)
        {
            const Animated          target = animated (entity);
            const Animation_Graph & graph  = graph_of (target);

            *value = of (target, [&] { return target.animator.player.get (graph, text_of (name, size)); });
            return 0;
        }

        /// `fade` negative: the one of the Animator, or a fifth of a second with a graph.
        int anim_play (Entity entity, const char * name, int size, float fade)
        {
            const Animated    target   = animated (entity);
            const std::string wanted   = text_of (name, size);
            Animator        & animator = target.animator;

            if (animator.graph && !animator.graph->layers.empty ())
            {
                of (target, [&] { animator.player.play (*animator.graph, wanted, fade < 0.f ? 0.2f : fade); });
                return 0;
            }

            if (!animator.model || !animator.model->find_clip (wanted)) throw std::runtime_error ("the model of " + target.name + " has no clip '" + wanted + "'");

            animator.clip = wanted;
            if (fade >= 0.f) animator.fade_seconds = fade;
            return 0;
        }

        /// The state of a layer; an empty name is the first one.
        int anim_state (Entity entity, const char * name, int size, Cs_Value * value)
        {
            const Animated    target   = animated (entity);
            const std::string wanted   = text_of (name, size);
            Animator        & animator = target.animator;

            std::string state = animator.clip;

            if (animator.graph && !animator.graph->layers.empty ())
            {
                const auto & layers = animator.graph->layers;
                std::size_t  layer  = 0;

                while (!wanted.empty () && layer < layers.size () && layers[layer].name != wanted) ++layer;

                if (layer == layers.size ()) throw std::runtime_error ("the animation of " + target.name + " has no layer '" + wanted + "'");

                state = animator.player.get_state (*animator.graph, layer);
                if (state.empty ()) state = layers[layer].first;             // before the first update
            }

            Script_Value & kept = cs_state ().answer;
            kept   = std::move(state);
            *value = to_cs (kept);
            return 0;
        }

        // --------------------------------------------------------------------
        // Other scripts

        Cs_Script * script_at (Entity entity, std::size_t index, bool & more)
        {
            Script_Component * component = cs_registry ().valid (entity) ? cs_registry ().try_get< Script_Component >(entity) : nullptr;

            more = component && index < component->scripts.size ();

            return more ? dynamic_cast< Cs_Script * >(component->scripts[index].get ()) : nullptr;
        }

        /// The objects of C# of the scripts of an object, made now if they were not.
        int wake (Entity entity)
        {
            Cs_Runtime::State & state = cs_state ();

            bool more = true;

            for (std::size_t i = 0; more; ++i)
            {
                if (Cs_Script * script = script_at (entity, i, more); script && state.scripts) state.scripts->prepare (*script, entity), script->wake ();
            }

            return 0;
        }

        int add_script (Entity entity, const char * name, int size)
        {
            Cs_Runtime::State & state = cs_state ();
            const std::string   wanted = text_of (name, size);

            living (entity);

            std::string file;

            for (const auto & [each, stamp] : state.built)
            {
                if (platform::to_utf8 (platform::from_utf8 (each).stem ()) == wanted && state.find_class (each)) file = each;
            }

            if (file.empty () || !state.scripts) throw std::runtime_error ("there is no script " + wanted + ".cs with a class " + wanted);

            Registry & registry = cs_registry ();

            if (!registry.has< Script_Component >(entity)) registry.add< Script_Component >(entity);

            Cs_Script & script = registry.get< Script_Component >(entity).bind< Cs_Script >(state.runtime, file);

            state.scripts->prepare (script, entity);
            script.wake ();
            return 0;
        }

        /// At the end of the pass.
        int remove_script (Entity entity, int handle)
        {
            Cs_Runtime::State & state = cs_state ();
            Script_System     * scripts = state.scripts;

            bool more = true;

            for (std::size_t i = 0; more && scripts; ++i)
            {
                Cs_Script * script = script_at (entity, i, more);

                if (script && script->get_handle () == handle) scripts->request_later ([scripts, entity, script] { scripts->remove (entity, script); });
            }

            return 0;
        }

        /// SendMessage: to every script of the object, whatever its language.
        int send (Entity entity, const char * name, int size, const Cs_Value * values, int count)
        {
            living (entity);

            std::vector< Script_Value > arguments;
            for (int i = 0; i < count; ++i) arguments.push_back (from_cs (values[i]));

            if (Script_System * scripts = cs_state ().scripts) scripts->send (entity, text_of (name, size), arguments);
            return 0;
        }

        // --------------------------------------------------------------------
        // Events

        int listen (const char * name, int size)
        {
            cs_state ().listen (text_of (name, size));
            return 0;
        }

        int publish (const char * name, int size, const Cs_Pair * pairs, int count)
        {
            Cs_Runtime::State & state = cs_state ();
            const std::string   event = text_of (name, size);

            if (!state.events || !state.types) throw std::runtime_error ("there is no scene");

            std::vector< std::pair< std::string, Script_Value > > values;

            for (int i = 0; i < count; ++i) values.emplace_back (text_of (pairs[i].name, pairs[i].name_size), from_cs (pairs[i].value));

            if (const Type_Registry::Event_Type * type = state.types->find_event (event)) cs_publish (*type, *state.events, std::move(values));
            else state.events->publish (Script_Event{ event, std::move(values) });

            return 0;
        }

    }

    std::vector< Cs_Entry > cs_world_entries ()
    {
        return
        {
            cs_entry< &input_action    > ("input_action"),
            cs_entry< &input_direction > ("input_direction"),
            cs_entry< &input_key       > ("input_key"),
            cs_entry< &input_button    > ("input_button"),
            cs_entry< &input_mouse     > ("input_mouse"),
            cs_entry< &capture_mouse   > ("capture_mouse"),
            cs_entry< &cast_ray        > ("raycast"),
            cs_entry< &overlap         > ("overlap"),
            cs_entry< &get_body        > ("get_body"),
            cs_entry< &set_body        > ("set_body"),
            cs_entry< &push            > ("push"),
            cs_entry< &play_sound      > ("play_sound"),
            cs_entry< &sound_volume    > ("sound_volume"),
            cs_entry< &anim_set        > ("anim_set"),
            cs_entry< &anim_get        > ("anim_get"),
            cs_entry< &anim_play       > ("anim_play"),
            cs_entry< &anim_state      > ("anim_state"),
            cs_entry< &wake            > ("wake"),
            cs_entry< &add_script      > ("add_script"),
            cs_entry< &remove_script   > ("remove_script"),
            cs_entry< &send            > ("send"),
            cs_entry< &listen          > ("listen"),
            cs_entry< &publish         > ("publish"),
        };
    }

}
