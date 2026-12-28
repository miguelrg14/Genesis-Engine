// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Cs_State.hpp"

#include "../scene/Json_Archive.hpp"

#include "core/Log.hpp"
#include "core/Platform.hpp"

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
            if (state.assembly) state.api->unload (state.assembly);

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

        std::future< Cs_Build > start_build (Cs_Runtime::State & state, const Cs_Stamps & stamps, std::launch how)
        {
            std::vector< fs::path > sources;
            for (const auto & [file, stamp] : stamps) sources.push_back (platform::from_utf8 (state.assets + file));

            state.built = stamps;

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

    Cs_Runtime::Cs_Runtime (std::string assets_folder, fs::path engine_folder)
    :
        state(std::make_unique< State >())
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
        if (state->assembly) state->api->unload (state->assembly);
    }

    void Cs_Runtime::connect (Registry & registry, Scene & scene)
    {
        state->registry = &registry;
        state->scene    = &scene;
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
            Cs_Stamps now = scan (state->assets);

            // Twice the same: an editor can be saving several files in a row.
            if (now != state->built && !(now.empty () && !state->has_built))
            {
                if (now == state->seen && prepare (*state)) state->building = start_build (*state, now, std::launch::async);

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

        if (!state->api || !state->objects) return;

        state->time += delta_time;
        state->api->tick (delta_time, state->time, ++state->frame);
    }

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
