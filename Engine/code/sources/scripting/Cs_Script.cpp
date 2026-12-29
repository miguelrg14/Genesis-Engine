// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "scripting/Cs_Script.hpp"

#include "Cs_State.hpp"
#include "Script_Fields.hpp"

#include "components/Name.hpp"
#include "core/Log.hpp"
#include "ecs/Registry.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace engine
{

    Cs_Script::Cs_Script (Cs_Runtime & given_runtime, std::string given_file)
    :
        runtime(given_runtime),
        file   (std::move(given_file))
    {
    }

    Cs_Script::~Cs_Script () { release (); }

    bool Cs_Script::sync ()
    {
        Cs_Runtime::State & state = *runtime.state;

        // Every frame, for every object: nothing is looked up while there is no new version.
        if (generation && generation == state.generation) return true;

        state.require ();

        const Cs_Class * found = state.find_class (file);

        if (!found || !found->problem.empty ())
        {
            // Its class is gone: the values stay.
            if (generation != state.generation) { pull (); release (); }
            return false;
        }

        if (generation == state.generation) return true;

        pull    ();
        release ();                                     // of the version before: a new one is made when it runs

        slots      = mix_slots (slots, found->fields, kept, file);
        generation = state.generation;
        stopped    = false;
        error.clear ();

        return true;
    }

    void Cs_Script::reflect (Archive & archive)
    {
        if (!sync () && slots.empty ()) { archive.keep (kept); return; }

        pull ();

        for (Script_Slot & slot : slots)
        {
            const Script_Value before = slot.value;

            visit_safely (archive, file, slot.field, slot.value);

            if (handle && before != slot.value) push (slot);
        }
    }

    void Cs_Script::create ()
    {
        Cs_Runtime::State & state = *runtime.state;

        const Cs_Class * found = state.find_class (file);
        if (!found) return;

        const Cs_Scope scope (state);

        // The first one of a game: its clock starts with this frame.
        if (!state.playing)
        {
            state.playing     = true;
            state.time        = state.step;
            state.frame       = 1;
            state.left_over   = 0.f;
            state.fixed_steps = 0;
            state.api->tick (state.step, state.time, state.frame);
        }

        const int made = state.api->create (state.assembly, found->key.data (), int(found->key.size ()), entity (), &methods);

        if (made < 0) { call (-1); return; }            // says why

        handle = made;
        spent  = &state.spent[file];                    // a map does not move them
        ++state.objects;
        ++state.costs.try_emplace (file, Cs_Runtime::Cost{ file }).first->second.objects;

        for (const Script_Slot & slot : slots) push (slot);

        call (int(Cs_Method::awake));
        call (int(Cs_Method::on_enable));
    }

    void Cs_Script::release ()
    {
        if (!handle) return;

        Cs_Runtime::State & state = *runtime.state;

        state.api->release (handle);

        handle  = 0;
        methods = 0;
        started = false;
        late    = true;
        --state.objects;
        --state.costs[file].objects;
    }

    void Cs_Script::pull ()
    {
        if (!handle) return;

        using Kind = Script_Field::Kind;

        const Cs_Scope scope (*runtime.state);

        for (Script_Slot & slot : slots)
        {
            Cs_Value value;

            if (runtime.state->api->get_field (handle, slot.field.name.data (), int(slot.field.name.size ()), &value) != 0 || value.kind != int(slot.field.kind)) continue;

            switch (slot.field.kind)
            {
                case Kind::toggle:   slot.value = value.whole != 0;                                      break;
                case Kind::number:   slot.value = value.number;                                          break;
                case Kind::whole:    slot.value = double(value.whole);                                   break;
                case Kind::text:     slot.value = std::string(static_cast< const char * >(value.data), std::size_t(value.count)); break;
                case Kind::vec2:     slot.value = glm::vec2(value.v[0], value.v[1]);                     break;
                case Kind::vec3:
                case Kind::color:    slot.value = glm::vec3(value.v[0], value.v[1], value.v[2]);         break;
                case Kind::rotation: slot.value = glm::quat(value.v[3], value.v[0], value.v[1], value.v[2]); break;
                case Kind::object:   slot.value = Script_Link{ value.entity };                           break;
                default:                                                                                 break;
            }
        }
    }

    void Cs_Script::push (const Script_Slot & slot)
    {
        using Kind = Script_Field::Kind;

        Cs_Value value;
        value.kind = int(slot.field.kind);

        const auto numbers = [&value] (const float * from, int count) { std::copy_n (from, count, value.v); };

        switch (slot.field.kind)
        {
            case Kind::toggle:   value.whole  = std::get< bool >(slot.value) ? 1 : 0;              break;
            case Kind::number:   value.number = std::get< double >(slot.value);                    break;
            case Kind::whole:    value.whole  = std::llround (std::get< double >(slot.value));     break;
            case Kind::text:
            {
                const std::string & text = std::get< std::string >(slot.value);
                value.data  = text.data ();
                value.count = int(text.size ());
                break;
            }
            case Kind::vec2:     numbers (&std::get< glm::vec2 >(slot.value).x, 2);                break;
            case Kind::vec3:
            case Kind::color:    numbers (&std::get< glm::vec3 >(slot.value).x, 3);                break;
            case Kind::rotation: numbers (&std::get< glm::quat >(slot.value).x, 4);                break;
            case Kind::object:   value.entity = std::get< Script_Link >(slot.value).entity;        break;
            default:             return;
        }

        const Cs_Scope scope (*runtime.state);

        runtime.state->api->set_field (handle, slot.field.name.data (), int(slot.field.name.size ()), &value);
    }

    /// A method of the script; -1 only says the error that C# left.
    void Cs_Script::call (int method, const Cs_Value * arguments, int count)
    {
        Cs_Runtime::State & state = *runtime.state;

        if (method >= 0)
        {
            // Update also runs its coroutines, and FixedUpdate the ones that wait for it.
            const bool always = method == int(Cs_Method::update) || method == int(Cs_Method::fixed_update);

            if (stopped || !handle || !(always || (methods & (1 << method)))) return;

            const Cs_Scope scope (state);
            if (state.api->call (handle, method, arguments, count) == 0) return;
        }

        fail ();
    }

    void Cs_Script::fail ()
    {
        Cs_Runtime::State & state = *runtime.state;

        stopped = true;

        // The first line says what and where; the rest is the trace.
        error = state.last_error.substr (0, state.last_error.find ('\n'));
        if (error.find (".cs:") == std::string::npos) error = file + ": " + error;

        // One line for each mistake, not one for each object or frame.
        if (!state.said.insert (error).second) return;

        const Name * name = registry ().try_get< Name >(entity ());

        std::string trace = state.last_error.substr (std::min (state.last_error.find ('\n'), state.last_error.size ()));
        while (!trace.empty () && (trace.back () == '\n' || trace.back () == '\r')) trace.pop_back ();

        log_error ("Script: %s (on '%s'; it stops there until the file is saved)%s", error.c_str (), name ? name->value.c_str () : "an object", trace.c_str ());
    }

    void Cs_Script::wake ()
    {
        if (sync () && !stopped && !handle) create ();
    }

    void Cs_Script::callback (Cs_Method method, const std::vector< Script_Value > & arguments)
    {
        wake ();

        if (!handle || stopped || !(methods & (1 << int(method)))) return;

        if (!std::exchange (started, true)) call (int(Cs_Method::start));

        std::vector< Cs_Value > values;
        for (const Script_Value & argument : arguments) values.push_back (to_cs (argument));

        call (int(method), values.data (), int(values.size ()));
    }

    void Cs_Script::receive (const std::string & name, std::span< const Script_Value > arguments)
    {
        wake ();

        if (!handle || stopped) return;

        std::vector< Cs_Value > values;
        for (const Script_Value & argument : arguments) values.push_back (to_cs (argument));

        Cs_Runtime::State & state = *runtime.state;
        const Cs_Scope      scope (state);

        if (state.api->send (handle, name.data (), int(name.size ()), values.data (), int(values.size ())) != 0) fail ();
    }

    void Cs_Script::on_create ()
    {
        if (sync () && !stopped && !handle) create ();
    }

    void Cs_Script::on_update (float delta_time)
    {
        (void)delta_time;                               // C# reads Time.deltaTime

        if (!sync () || stopped) return;

        const auto before = std::chrono::steady_clock::now ();

        // Also after the files were saved while playing: the new object starts again.
        if (!handle) create ();
        if (handle && !std::exchange (started, true)) call (int(Cs_Method::start));

        for (int i = 0; i < runtime.state->fixed_steps; ++i) call (int(Cs_Method::fixed_update));

        call (int(Cs_Method::update));

        if (spent) *spent += std::chrono::duration< float, std::milli >(std::chrono::steady_clock::now () - before).count ();
    }

    void Cs_Script::on_late_update (float)
    {
        if (handle && !(methods & (1 << int(Cs_Method::late_update)))) late = false;

        if (!started || !(methods & (1 << int(Cs_Method::late_update)))) return;

        const auto before = std::chrono::steady_clock::now ();

        call (int(Cs_Method::late_update));

        *spent += std::chrono::duration< float, std::milli >(std::chrono::steady_clock::now () - before).count ();
    }

    void Cs_Script::on_destroy ()
    {
        call (int(Cs_Method::on_disable));
        call (int(Cs_Method::on_destroy));

        pull    ();
        release ();
        stopped = false;
        error.clear ();
    }

    Script_Value Cs_Script::get_value (const std::string & name)
    {
        sync ();
        pull ();

        const auto found = std::ranges::find (slots, name, [] (const Script_Slot & each) -> const std::string & { return each.field.name; });

        return found == slots.end () ? Script_Value{} : found->value;
    }

    std::string Cs_Script::get_problem ()
    {
        sync ();

        if (const std::string problem = runtime.problem_of (file); !problem.empty ()) return problem;

        return error;
    }

}
