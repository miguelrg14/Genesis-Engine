// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Cs_State.hpp"

#include "../scene/Json_Archive.hpp"

#include "components/Transform.hpp"
#include "core/Log.hpp"
#include "core/Platform.hpp"
#include "ecs/Registry.hpp"
#include "events/Animation_Events.hpp"
#include "events/Collision_Events.hpp"
#include "events/Ui_Events.hpp"
#include "scripting/Cs_Script.hpp"
#include "scripting/Script_Component.hpp"
#include "systems/Script_System.hpp"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <fstream>
#include <iterator>
#include <thread>

namespace engine
{

    namespace fs = std::filesystem;

    namespace
    {

        constexpr const char * no_dotnet = "The scripts in C# need the .NET SDK 10 or later. The rest of the project works.";

        Cs_Stamps scan (const std::string & assets)
        {
            Cs_Stamps       stamps;
            std::error_code error;

            for (fs::recursive_directory_iterator each (platform::from_utf8 (assets), error), end; !error && each != end; each.increment (error))
            {
                const std::wstring & name = each->path ().native ();

                if (name.size () < 3 || _wcsicmp (name.c_str () + name.size () - 3, L".cs") != 0 || !each->is_regular_file (error)) continue;

                stamps[platform::to_utf8 (each->path ()).substr (assets.size ())] = { each->file_size (error), each->last_write_time (error) };
            }

            return stamps;
        }

        std::string stem_of (const std::string & file) { return platform::to_utf8 (platform::from_utf8 (file).stem ()); }

        std::string read_bytes (const fs::path & file)
        {
            // An antivirus can hold a new DLL for an instant.
            for (int attempt = 0; attempt < 20; ++attempt)
            {
                std::ifstream stream(file, std::ios::binary);

                if (stream) return { std::istreambuf_iterator< char >(stream), std::istreambuf_iterator< char >() };

                std::this_thread::sleep_for (std::chrono::milliseconds(50));
            }

            return {};
        }

        Script_Field read_field (const Json & json)
        {
            using Kind = Script_Field::Kind;

            Script_Field field;
            field.name         = json.at ("name").get< std::string >();
            field.kind         = Kind(json.at ("kind").get< int >());
            field.is_transform = json.contains ("transform");

            const auto number = [&json] (std::size_t place) { return json.at ("first").at (place).get< float >(); };

            switch (field.kind)
            {
                case Kind::toggle:   field.first = json.at ("first").get< bool >();          break;
                case Kind::number:
                case Kind::whole:    field.first = json.at ("first").get< double >();        break;
                case Kind::text:     field.first = json.at ("first").get< std::string >();   break;
                case Kind::vec2:     field.first = glm::vec2(number (0), number (1));        break;
                case Kind::vec3:
                case Kind::color:    field.first = glm::vec3(number (0), number (1), number (2)); break;
                case Kind::rotation: field.first = glm::quat(number (3), number (0), number (1), number (2)); break;
                default:             field.first = Script_Link{};                            break;
            }

            return field;
        }

        /// What can be said of a compilation: it is loaded if it was good.
        void apply (Cs_Runtime::State & state, const Cs_Build & build)
        {
            std::vector< std::string > old;
            for (const Compiler_Message & message : state.messages) old.push_back (message.text);

            if (state.forget && !old.empty ()) state.forget (old);

            state.messages  = build.messages;
            state.failed    = !build.ok;
            state.has_built = true;

            for (const Compiler_Message & message : build.messages)
            {
                if (message.is_error) log_error   ("%s", message.text.c_str ());
                else                  log_warning ("%s", message.text.c_str ());
            }

            if (!build.ok) return;

            const fs::path    bin = state.project / ".genesis/csharp/bin";
            const std::string dll = read_bytes (bin / "Scripts.dll"), pdb = read_bytes (bin / "Scripts.pdb");

            const Cs_Scope scope (state);
            Cs_Value       description;

            const int assembly = state.api->load (dll.data (), int(dll.size ()), pdb.data (), int(pdb.size ()),
                                                  state.assets.data (), int(state.assets.size ()), &description);

            if (assembly < 0)
            {
                state.failed = true;
                log_error ("C#: the scripts could not be loaded: %s", state.last_error.c_str ());
                return;
            }

            const Json classes = Json::parse (std::string(static_cast< const char * >(description.data), std::size_t(description.count)));

            state.classes.clear ();

            for (const Json & each : classes)
            {
                Cs_Class found;
                found.key     = each.value ("key",     std::string{});
                found.problem = each.value ("problem", std::string{});

                if (found.problem.empty ()) for (const Json & field : each.at ("fields")) found.fields.push_back (read_field (field));

                state.classes[each.at ("name").get< std::string >()].push_back (std::move(found));
            }

            // Its objects are still alive: each script takes their values before letting them go.
            if (state.assembly)
            {
                state.api->reset ();                    // its coroutines, events and pending work
                state.api->unload (state.assembly);
            }

            state.assembly = assembly;
            ++state.generation;
            state.said.clear ();
        }

        /// Starts .NET if it is there. False if C# cannot run on this computer.
        bool prepare (Cs_Runtime::State & state)
        {
            state.needed = true;

            if (!state.unavailable.empty ()) return false;
            if (state.api) return true;

            const auto give_up = [&state] (std::string reason)
            {
                state.unavailable = std::move(reason);
                log_error ("C#: %s", state.unavailable.c_str ());
                return false;
            };

            const fs::path root    = find_dotnet_root ();
            const fs::path runtime = find_highest_version (root / "shared/Microsoft.NETCore.App");

            if (root.empty () || runtime.empty () || std::atoi (platform::to_utf8 (runtime.filename ()).c_str ()) < 10)
            {
                state.no_dotnet = true;
                return give_up (no_dotnet);
            }

            std::error_code error;

            if (!fs::exists (state.scripting, error)) return give_up ("csharp/Genesis.Scripting.dll is missing: build the engine with the .NET SDK 10 or later.");

            try                                      { state.api = &start_dotnet (root, state.scripting); }
            catch (const std::exception & exception) { return give_up (exception.what ()); }

            return true;
        }

        /// Empty if it is not there; without waiting for it, as read_bytes does.
        std::string read_bytes_of (const fs::path & file)
        {
            std::ifstream stream(file, std::ios::binary);
            return { std::istreambuf_iterator< char >(stream), std::istreambuf_iterator< char >() };
        }

        std::future< Cs_Build > start_build (Cs_Runtime::State & state, const Cs_Stamps & stamps, std::launch how)
        {
            std::vector< fs::path > sources;
            for (const auto & [file, stamp] : stamps) sources.push_back (platform::from_utf8 (state.assets + file));

            state.built = stamps;

            // The components of the game, as classes of C#.
            const fs::path    generated = state.project / ".genesis/csharp/Game_Components.g.cs";
            const std::string classes   = state.types ? write_game_bindings (*state.types) : std::string{};

            if (!classes.empty ())
            {
                std::error_code error;
                fs::create_directories (generated.parent_path (), error);

                if (read_bytes_of (generated) != classes) std::ofstream (generated, std::ios::binary) << classes;

                sources.push_back (generated);
            }

            return std::async (how, [root = find_dotnet_root (), project = state.project, scripting = state.scripting,
                                     sources = std::move(sources), assets = state.assets]
            {
                try                                      { return compile_scripts (root, project, scripting, sources, assets); }
                catch (const std::exception & exception) { return Cs_Build{ false, { { true, {}, std::string("C#: ") + exception.what () } } }; }
            });
        }

        void wait (Cs_Runtime::State & state)
        {
            if (state.building.valid ()) apply (state, state.building.get ());
        }

    }

    void Cs_Runtime::State::require ()
    {
        needed = true;

        if (has_built || !unavailable.empty ()) return;

        if (!building.valid ())
        {
            const Cs_Stamps now = scan (assets);
            if (now.empty () || !prepare (*this)) return;

            seen     = now;
            building = start_build (*this, now, std::launch::deferred);
        }

        wait (*this);
    }

    const Cs_Class * Cs_Runtime::State::find_class (const std::string & file)
    {
        const auto found = classes.find (stem_of (file));

        // Two files, or two classes, of the same name: it cannot be known which one is meant.
        const auto same_name = [name = stem_of (file)] (const auto & each) { return stem_of (each.first) == name; };

        if (!built.contains (file) || std::ranges::count_if (built, same_name) > 1) return nullptr;

        return found == classes.end () || found->second.size () != 1 ? nullptr : &found->second.front ();
    }

    void Cs_Runtime::State::listen (const std::string & event)
    {
        if (!events || !types) return;

        // All the events without a type of C++ come in one subscription.
        const Type_Registry::Event_Type * type = types->find_event (event);

        if (!heard.insert (type ? event : "*").second) return;

        const std::weak_ptr< bool > living = alive;

        if (type)
        {
            type->subscribe (*events, [this, living, event] (const Type_Registry::Event_Visit & visit)
            {
                if (!living.expired ()) tell (event, cs_collect (visit));
            });
        }
        else
        {
            events->subscribe< Script_Event >([this, living] (const Script_Event & sent)
            {
                if (!living.expired ()) tell (sent.name, sent.values);
            });
        }
    }

    void Cs_Runtime::State::tell (const std::string & event, const std::vector< std::pair< std::string, Script_Value > > & values)
    {
        if (!playing) return;

        std::vector< Cs_Pair > pairs(values.size ());

        for (std::size_t i = 0; i < values.size (); ++i)
        {
            pairs[i].name      = values[i].first.data ();
            pairs[i].name_size = int(values[i].first.size ());
            pairs[i].value     = to_cs (values[i].second);
        }

        const Cs_Scope scope (*this);

        api->heard (event.data (), int(event.size ()), pairs.data (), int(pairs.size ()));
    }

    void Cs_Runtime::State::call_back (Entity entity, Cs_Method method, const std::vector< Script_Value > & arguments)
    {
        if (!assembly || !scripts) return;

        // The component is looked for each time: what a script does can move it.
        for (std::size_t i = 0; ; ++i)
        {
            Script_Component * component = registry->valid (entity) ? registry->try_get< Script_Component >(entity) : nullptr;

            if (!component || i >= component->scripts.size ()) return;

            if (auto * script = dynamic_cast< Cs_Script * >(component->scripts[i].get ()))
            {
                scripts->prepare (*script, entity);
                script->callback (method, arguments);
            }
        }
    }

    void Cs_Runtime::State::subscribe ()
    {
        const std::weak_ptr< bool > living = alive;

        events->subscribe< Trigger_Enter >([this, living] (const Trigger_Enter & event)
        {
            if (living.expired ()) return;

            call_back (event.trigger, Cs_Method::trigger_enter, { Script_Link{ event.other   } });
            call_back (event.other,   Cs_Method::trigger_enter, { Script_Link{ event.trigger } });
        });

        events->subscribe< Trigger_Exit >([this, living] (const Trigger_Exit & event)
        {
            if (living.expired ()) return;

            call_back (event.trigger, Cs_Method::trigger_exit, { Script_Link{ event.other   } });
            call_back (event.other,   Cs_Method::trigger_exit, { Script_Link{ event.trigger } });
        });

        events->subscribe< Collision_Enter >([this, living] (const Collision_Enter & event)
        {
            if (living.expired ()) return;

            // The normal goes from the other one towards the object that is told.
            const double speed = event.impact_speed;

            call_back (event.a, Cs_Method::collision_enter, { Script_Link{ event.b },  event.normal, speed });
            call_back (event.b, Cs_Method::collision_enter, { Script_Link{ event.a }, -event.normal, speed });
        });

        events->subscribe< Animation_Event >([this, living] (const Animation_Event & event)
        {
            if (living.expired ()) return;

            // Also what it hangs from: the script is usually there, and the model below.
            for (Entity entity = event.entity; registry->valid (entity); )
            {
                const Transform * const transform = registry->try_get< Transform >(entity);
                const Entity            parent    = transform ? transform->parent : null_entity;

                call_back (entity, Cs_Method::animation_event, { event.name });
                entity = parent;
            }
        });

        events->subscribe< Ui_Clicked >([this, living] (const Ui_Clicked & event)
        {
            if (!living.expired ()) call_back (event.button, Cs_Method::click, {});
        });

        events->subscribe< Ui_Changed >([this, living] (const Ui_Changed & event)
        {
            if (!living.expired ()) call_back (event.bar, Cs_Method::changed, { double(event.value) });
        });
    }

    Cs_Runtime::Cs_Runtime (std::string assets_folder, fs::path engine_folder)
    :
        state(std::make_unique< State >(*this))
    {
        std::error_code error;

        fs::path assets = fs::absolute (platform::from_utf8 (assets_folder), error).lexically_normal ();
        if (!assets.has_filename ()) assets = assets.parent_path ();               // the '/' at the end

        state->project = assets.parent_path ();
        state->assets  = platform::to_utf8 (assets) + "/";
        std::ranges::replace (state->assets, '\\', '/');

        if (engine_folder.empty ()) engine_folder = platform::get_executable ().parent_path ();
        state->scripting = engine_folder / "csharp/Genesis.Scripting.dll";
    }

    Cs_Runtime::~Cs_Runtime ()
    {
        if (state->building.valid ()) state->building.wait ();
        if (state->assembly)
        {
            state->api->reset ();
            state->api->unload (state->assembly);
        }

        if (state->watch) FindCloseChangeNotification (state->watch);
    }

    void Cs_Runtime::connect (const Services & services)
    {
        state->registry  = &services.registry;
        state->events    = &services.events;
        state->types     = &services.types;
        state->scene     = &services.scene;
        state->input     = &services.input;
        state->scripts   = &services.scripts;
        state->resources = services.resources;
        state->physics   = services.physics;
        state->audio     = services.audio;
        state->window    = services.window;

        state->subscribe ();
    }

    const std::vector< Script_Field > & Cs_Runtime::fields_of (const std::string & file)
    {
        static const std::vector< Script_Field > none;

        state->require ();

        const Cs_Class * found = state->find_class (file);

        return found ? found->fields : none;
    }

    std::string Cs_Runtime::problem_of (const std::string & file)
    {
        state->require ();

        if (!state->unavailable.empty ()) return state->unavailable;

        for (const Compiler_Message & message : state->messages)
        {
            if (message.is_error && (message.file == file || message.file.empty ())) return message.text;
        }

        const std::string name  = stem_of (file);
        const Cs_Class  * found = state->find_class (file);

        if (found && !found->problem.empty ()) return found->problem;
        if (found) return state->failed ? "Other scripts have errors." : "";

        if (!state->built.contains (file) || state->building.valid ()) return "Compiling...";

        if (std::ranges::count_if (state->built, [&] (const auto & each) { return stem_of (each.first) == name; }) > 1)
        {
            return "There are two files called " + name + ".cs: rename one of them.";
        }

        if (state->failed) return "Other scripts have errors.";

        if (const auto same = state->classes.find (name); same != state->classes.end () && same->second.size () > 1)
        {
            return "There are two classes called " + name + ": rename one of them.";
        }

        return "There is no class " + name + " in this file: the class has to be called like the file and derive from Behaviour.";
    }

    std::vector< std::string > Cs_Runtime::reload_changed ()
    {
        const unsigned before = state->generation;

        if (!state->unavailable.empty ()) return {};

        if (state->building.valid ())
        {
            if (state->building.wait_for (std::chrono::seconds(0)) == std::future_status::ready) wait (*state);
        }
        else
        {
            // Windows says when something is written: the folder, which can be big, is only gone over then.
            if (!state->watch)
            {
                const HANDLE watch = FindFirstChangeNotificationW (platform::from_utf8 (state->assets).c_str (), TRUE,
                    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);

                if (watch != INVALID_HANDLE_VALUE) state->watch = watch;
            }

            if (!state->watch) state->dirty = true;
            else if (WaitForSingleObject (state->watch, 0) == WAIT_OBJECT_0)
            {
                FindNextChangeNotification (state->watch);
                state->dirty = true;
            }

            if (state->dirty)
            {
                Cs_Stamps now = scan (state->assets);

                // Twice the same: an editor can be saving several files in a row.
                if (now != state->built && !(now.empty () && !state->has_built))
                {
                    if (now == state->seen && prepare (*state)) state->building = start_build (*state, now, std::launch::async);
                }
                else state->dirty = false;

                state->seen = std::move(now);
            }
        }

        std::vector< std::string > files;

        if (state->generation != before) for (const auto & [file, stamp] : state->built) files.push_back (file);

        return files;
    }

    void Cs_Runtime::finish ()
    {
        if (!state->unavailable.empty ()) return;

        wait (*state);

        const Cs_Stamps now = scan (state->assets);

        if (now == state->built || (now.empty () && !state->has_built) || !prepare (*state)) return;

        state->seen     = now;
        state->building = start_build (*state, now, std::launch::deferred);
        wait (*state);
    }

    void Cs_Runtime::advance (float delta_time)
    {
        for (auto & [file, cost] : state->costs) cost.milliseconds = std::exchange (state->spent[file], 0.f);

        state->step = delta_time;

        if (!state->api || !state->playing) return;

        // The fixed steps have the rhythm of the physics. At most 8 in a frame, after a stop.
        constexpr float fixed = 1.f / 60.f;

        state->left_over  += delta_time;
        state->fixed_steps = 0;

        while (state->left_over >= fixed - 1e-6f && state->fixed_steps < 8)
        {
            state->left_over -= fixed;
            ++state->fixed_steps;
        }

        if (state->fixed_steps == 8) state->left_over = 0.f;

        const Cs_Scope scope (*state);

        state->time += delta_time;
        state->api->tick (delta_time, state->time, ++state->frame);
    }

    void Cs_Runtime::stop ()
    {
        state->next_scene.reset ();

        if (!std::exchange (state->playing, false)) return;

        const Cs_Scope scope (*state);

        state->api->reset ();
    }

    std::optional< std::string > Cs_Runtime::take_scene () { return std::exchange (state->next_scene, std::nullopt); }

    bool Cs_Runtime::has_started       () const { return state->needed;    }
    bool Cs_Runtime::is_missing_dotnet () const { return state->no_dotnet; }

    std::string Cs_Runtime::get_status () const
    {
        if (!state->unavailable.empty ()) return "C# is not available";
        if (state->building.valid     ()) return "Compiling C#...";

        const auto errors = std::ranges::count_if (state->messages, &Compiler_Message::is_error);

        if (state->failed) return std::to_string (errors) + (errors == 1 ? " error in C#" : " errors in C#");

        return state->assembly ? "C# ready" : "";
    }

    void Cs_Runtime::set_forget (std::function< void (const std::vector< std::string > &) > forget)
    {
        state->forget = std::move(forget);
    }

    std::vector< Cs_Runtime::Cost > Cs_Runtime::get_costs () const
    {
        std::vector< Cost > costs;
        for (const auto & [file, cost] : state->costs) costs.push_back (cost);
        return costs;
    }

}
