// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Scripts in C#. Those that need the .NET SDK go through the real compiler, and are skipped without it.

#include "Input_Tester.hpp"
#include "Test_Framework.hpp"

#include <components.hpp>
#include <core/Code_Place.hpp>
#include <core/Input.hpp>
#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <editor/Asset_Files.hpp>
#include <events/Animation_Events.hpp>
#include <events/Collision_Events.hpp>
#include <events/Ui_Events.hpp>
#include <resources/Resource_Manager.hpp>
#include <scene/Scene.hpp>
#include <scene/Type_Registry.hpp>
#include <scripting/Cs_Runtime.hpp>
#include <scripting/Cs_Script.hpp>
#include <scripting/Cs_Tools.hpp>
#include <scripting/Lua_Runtime.hpp>
#include <scripting/Lua_Script.hpp>
#include <scripting/Script_Component.hpp>
#include <systems/Collision_System.hpp>
#include <systems/Physics_System.hpp>
#include <systems/Script_System.hpp>
#include <systems/Transform_System.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace engine;

namespace fs = std::filesystem;

namespace
{

    /// Every message, kept: MSBuild takes a line with "ERROR:" for one of its own.
    struct Kept_Log
    {
        std::vector< std::string > lines;
        SDL_LogOutputFunction      before      = nullptr;
        void                     * before_data = nullptr;

        Kept_Log ()
        {
            SDL_LogGetOutputFunction (&before, &before_data);
            SDL_LogSetOutputFunction ([] (void * data, int, SDL_LogPriority, const char * message) { static_cast< Kept_Log * >(data)->lines.emplace_back (message); }, this);
        }

        Kept_Log (const Kept_Log & ) = delete;
       ~Kept_Log () { SDL_LogSetOutputFunction (before, before_data); }

        std::size_t count (const std::string & part) const
        {
            return std::size_t(std::ranges::count_if (lines, [&] (const std::string & line) { return line.find (part) != std::string::npos; }));
        }
    };

    /// A project in the temporary folder, with its assets.
    struct Cs_Folder
    {
        fs::path path;

        explicit Cs_Folder (const std::string & named = "genesis cs ")
        :
            path (fs::temp_directory_path () / platform::from_utf8 (named + std::to_string (std::chrono::steady_clock::now ().time_since_epoch ().count ())))
        {
            fs::create_directories (path / "assets/scripts");
        }

       ~Cs_Folder () { std::error_code error; fs::remove_all (path, error); }

        void write (const std::string & file, const std::string & text) const
        {
            std::ofstream (path / "assets" / file, std::ios::binary) << text;
        }

        /// A class in scripts/<name>.cs with that inside.
        void script (const std::string & name, const std::string & body) const
        {
            write ("scripts/" + name + ".cs", "using System;\nusing Genesis;\n\npublic class " + name + " : Behaviour\n{\n" + body + "\n}\n");
        }

        std::string root () const { return platform::to_utf8 (path / "assets") + "/"; }
    };

    struct Cs_World
    {
        Kept_Log      log;                               // first: it is the last to go
        std::unique_ptr< Cs_Folder > own;                // none with a folder that several share
        Cs_Folder   & folder;
        Lua_Runtime   lua { folder.root () };
        Cs_Runtime    cs  { folder.root () };            // before the registry, as in Application
        Event_Bus     events;
        Registry      registry;
        Type_Registry types;
        Resource_Manager resources { folder.root () };
        Scene         scene { registry, events, types, &resources };
        Input         input;
        Script_System scripts { registry, events, input, nullptr, &resources };
        Transform_System transforms { registry };
        Physics_System   physics    { registry, events, transforms };
        Collision_System collisions { registry, events, transforms };

        explicit Cs_World (const std::string & folder_name = "genesis cs ")
        :
            own    (std::make_unique< Cs_Folder >(folder_name)),
            folder (*own)
        {
            connect ();
        }

        explicit Cs_World (Cs_Folder & shared) : folder (shared) { connect (); }

        void connect ()
        {
            register_engine_types (types);

            types.add_script_files
            (
                ".lua",
                [this] (const std::string & file) -> std::unique_ptr< Script > { return std::make_unique< Lua_Script >(lua, file); },
                [] (Script & script, Archive & archive) { static_cast< Lua_Script & >(script).reflect (archive); }
            );
            types.add_script_files
            (
                ".cs",
                [this] (const std::string & file) -> std::unique_ptr< Script > { return std::make_unique< Cs_Script >(cs, file); },
                [] (Script & script, Archive & archive) { static_cast< Cs_Script & >(script).reflect (archive); }
            );

            lua.connect ({ registry, events, types, scene, input, scripts, &resources });
            cs .connect ({ registry, events, types, scene, input, scripts, &resources, &physics });
            scripts.set_physics (physics);
            scripts.set_scene (scene);
            scripts.set_lua (lua);
            scripts.set_cs  (cs);
        }

        Entity named (const std::string & name)
        {
            const Entity entity = registry.create ();
            registry.add< Name      >(entity, name);
            registry.add< Transform >(entity);
            return entity;
        }

        Cs_Script & add (Entity entity, const std::string & name)
        {
            if (!registry.has< Script_Component >(entity)) registry.add< Script_Component >(entity);

            return registry.get< Script_Component >(entity).bind< Cs_Script >(cs, "scripts/" + name + ".cs");
        }

        void      frame    (float delta_time = 0.1f) { scripts.execute (delta_time); }
        glm::vec3 position (Entity entity)           { return registry.get< Transform >(entity).position; }
    };

    void needs_dotnet ()
    {
        const fs::path root = find_dotnet_root ();

        if (root.empty () || find_highest_version (root / "sdk").empty ()) SKIP ("there is no .NET SDK");
        if (!fs::exists (platform::get_executable ().parent_path () / "csharp/Genesis.Scripting.dll")) SKIP ("csharp/Genesis.Scripting.dll was not built");
    }

    double number (Cs_Script & script, const std::string & field)
    {
        const Script_Value value = script.get_value (field);
        const double     * found = std::get_if< double >(&value);

        return found ? *found : -1e9;
    }

    bool near (const glm::vec3 & a, const glm::vec3 & b) { return glm::length (a - b) < 0.001f; }

    bool contains (const std::string & whole, const std::string & part) { return whole.find (part) != std::string::npos; }

}

// Without .NET ------------------------------------------------------------------------------------------------

TEST (script_files_of_two_languages_live_together)
{
    Cs_World world;

    const auto * lua = world.types.find_script (std::string("scripts/a.lua"));
    const auto * cs  = world.types.find_script (std::string("scripts/A.cs"));

    CHECK (lua && cs && lua != cs);
    CHECK (world.types.find_script (*cs->make ()) == cs);
    CHECK (world.types.find_script (*lua->make ()) == lua);
    CHECK (world.types.find_script (std::string("scripts/a.py")) == nullptr);
}

TEST (compiler_messages_are_read)
{
    const std::string assets = "C:/My games/uno/assets/";

    const auto error = read_compiler_message ("c:\\My games\\uno\\assets\\scripts\\Door.cs(12,5): error CS0103: El nombre 'x' no existe\r", assets);

    CHECK (error && error->is_error);
    CHECK (error->file == "scripts/Door.cs");
    CHECK (error->text == "scripts/Door.cs:12: El nombre 'x' no existe (CS0103)");

    const auto place = find_code_place (error->text);

    CHECK (place && place->file == "scripts/Door.cs" && place->line == 12);
    CHECK (find_code_place ("Script: scripts/My Door.cs:3: NullReferenceException: x")->file == "scripts/My Door.cs");

    const auto warning = read_compiler_message ("C:/My games/uno/assets/a.cs(1,2): warning CS0168: unused", assets);
    CHECK (warning && !warning->is_error);

    const auto general = read_compiler_message ("error CS2001: Source file could not be found.", assets);
    CHECK (general && general->file.empty () && general->text == "C#: Source file could not be found. (CS2001)");

    CHECK (!read_compiler_message ("Microsoft (R) Visual C# Compiler", assets));
}

TEST (the_highest_dotnet_is_chosen)
{
    Cs_Folder folder;

    for (const char * name : { "9.0.23", "10.0.16", "10.0.2", "11.0.0-preview.1", "11.0.0", "latest" }) fs::create_directories (folder.path / "fxr" / name);

    CHECK (find_highest_version (folder.path / "fxr").filename () == "11.0.0");
    CHECK (find_highest_version (folder.path / "fxr", 10).filename () == "10.0.16");
    CHECK (find_highest_version (folder.path / "nothing").empty ());
}

TEST (a_class_name_is_made_from_a_name)
{
    CHECK (make_class_name ("my door") == "MyDoor");
    CHECK (make_class_name ("Door") == "Door");
    CHECK (make_class_name ("big-red_door") == "BigRed_door");
    CHECK (find_class_name_problem ("Door").empty ());
    CHECK (!find_class_name_problem ("2Door").empty ());
    CHECK (!find_class_name_problem ("class").empty ());
    CHECK (!find_class_name_problem (make_class_name ("- -")).empty ());
    CHECK (contains (make_cs_script_text ("MyDoor"), "public class MyDoor : Behaviour"));
}

TEST (the_generated_files_are_up_to_date)
{
    const std::pair< const char *, std::string > generated[]
    {
        { "Native.g.cs", write_native_bindings () }, { "Components.g.cs", write_component_bindings () }
    };

    for (auto [name, here] : generated)
    {
        std::ifstream file(platform::get_executable ().parent_path () / "../../Scripting/Generated" / name, std::ios::binary);

        if (!file) SKIP ("the sources of the engine are not here");

        std::string there { std::istreambuf_iterator< char >(file), std::istreambuf_iterator< char >() };

        std::erase (there, '\r');
        std::erase (here,  '\r');

        // If it fails: Genesis_Engine_Tests.exe --write-bindings Scripting
        CHECK (there == here);
    }
}

TEST (a_project_without_cs_never_starts_dotnet)
{
    Cs_World world;

    world.folder.write ("scripts/a.lua", "local T = script ()\nfunction T:on_update (dt) end\n");

    const Entity entity = world.named ("box");
    world.registry.add< Script_Component >(entity).bind< Lua_Script >(world.lua, "scripts/a.lua");

    for (int i = 0; i < 3; ++i) { world.frame (); CHECK (world.cs.reload_changed ().empty ()); }
    world.cs.finish ();

    CHECK (!world.cs.has_started ());
    CHECK (world.cs.get_status ().empty ());
    CHECK (!fs::exists (world.folder.path / ".genesis"));
}

TEST (a_project_without_dotnet_keeps_its_scripts)
{
    wchar_t * set = nullptr;
    _wdupenv_s (&set, nullptr, L"DOTNET_ROOT");

    const std::wstring before = set ? set : L"";
    std::free (set);

    Cs_World world;
    _wputenv_s (L"DOTNET_ROOT", world.folder.path.c_str ());          // a folder with no .NET in it

    world.folder.script ("Door", "public float speed = 1f;");
    world.folder.write ("level.json", "{ \"entities\": [ { \"id\": 0, \"components\": { \"Transform\": {}, \"Scripts\": [ { \"type\": \"scripts/Door.cs\", \"speed\": 4.5 } ] } } ] }");

    bool        same = false;
    std::string problem, saved;

    try
    {
        world.scene.load ("level.json");
        world.scene.save ("copy.json");

        std::ifstream file(world.folder.path / "assets/copy.json", std::ios::binary);
        saved.assign (std::istreambuf_iterator< char >(file), std::istreambuf_iterator< char >());

        world.registry.view< Script_Component >().each ([&] (Entity, Script_Component & component) { problem = component.scripts.front ()->get_problem (); });
        world.frame ();
        same = true;
    }
    catch (...) { _wputenv_s (L"DOTNET_ROOT", before.c_str ()); throw; }

    _wputenv_s (L"DOTNET_ROOT", before.c_str ());

    CHECK (same);
    CHECK (contains (saved, "scripts/Door.cs") && contains (saved, "4.5"));
    CHECK (contains (problem, ".NET SDK 10"));
    CHECK (world.cs.is_missing_dotnet ());
    CHECK (world.log.count (".NET SDK 10") == 1);
}

TEST (games_with_cs_are_not_exported_yet)
{
    Cs_Folder folder;

    folder.script ("Door", "");
    folder.write ("level.json", "{}");

    Project project;
    project.name        = "Test";
    project.first_scene = "level.json";

    std::string said;

    try { export_project (project, folder.path, platform::get_executable (), folder.path.parent_path () / (folder.path.filename ().wstring () + L" built")); }
    catch (const std::exception & exception) { said = exception.what (); }

    CHECK (contains (said, "C# cannot be exported yet"));
    CHECK (!fs::exists (folder.path.parent_path () / (folder.path.filename ().wstring () + L" built")));
}

// With the .NET SDK ------------------------------------------------------------------------------------------

TEST (a_cs_script_moves_an_object)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Mover",
        "public float speed = 2f;\n"
        "void Update() { transform.position += Vector3.right * speed * Time.deltaTime; }");

    const Entity entity = world.named ("box");
    world.add (entity, "Mover");

    world.frame (0.5f);
    world.frame (0.5f);

    CHECK (near (world.position (entity), { 2.f, 0.f, 0.f }));
    CHECK (world.cs.get_status () == "C# ready");
    CHECK (world.cs.get_costs ().front ().objects == 1);
}

TEST (the_script_that_the_editor_makes_runs)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.write ("scripts/Spin.cs", make_cs_script_text ("Spin"));

    const Entity entity = world.named ("box");
    Cs_Script &  script = world.add (entity, "Spin");

    world.frame (1.f);

    CHECK (script.get_problem ().empty ());
    CHECK (std::abs (glm::degrees (glm::angle (world.registry.get< Transform >(entity).rotation)) - 45.f) < 0.01f);
}

TEST (cs_methods_run_in_their_order)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Order",
        "public string tag_ = \"x\";\n"
        "void Awake() => print(tag_ + \" Awake\");\n"
        "void OnEnable() => print(tag_ + \" OnEnable\");\n"
        "private void Start() => Console.WriteLine(tag_ + \" Start\");\n"
        "void Update() => print(tag_ + \" Update\");\n"
        "void LateUpdate() => print(tag_ + \" LateUpdate\");\n"
        "void OnDisable() => print(tag_ + \" OnDisable\");\n"
        "void OnDestroy() => print(tag_ + \" OnDestroy\");");

    world.add (world.named ("a"), "Order");

    world.frame ();
    world.scripts.finalize ();

    std::string seen;
    for (const std::string & line : world.log.lines) if (line.starts_with ("x ")) seen += line.substr (2) + " ";

    CHECK (seen == "Awake OnEnable Start Update LateUpdate OnDisable OnDestroy ");
}

TEST (late_update_runs_after_all)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Watch",
        "GameObject target;\n"
        "public float seen;\n"
        "void Start() { target = GameObject.Find(\"pushed\"); }\n"
        "void LateUpdate() { seen = target.transform.position.x; }");
    world.folder.script ("Push", "void Update() { transform.Translate(1f, 0f, 0f); }");

    const Entity watcher = world.named ("watcher"), pushed = world.named ("pushed");

    Cs_Script & watch = world.add (watcher, "Watch");
    world.add (pushed, "Push");

    CHECK (watch.get_value ("seen") == Script_Value{ 0.0 });

    world.frame ();

    CHECK (number (watch, "seen") == 1.0);
}

TEST (cs_fields_are_found_with_their_first_values)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Fields",
        "public bool open = true;\n"
        "public int count = 3;\n"
        "public float speed = 0.5f;\n"
        "public string title = \"Puerta ñ\";\n"
        "public Vector2 size = new Vector2(1, 2);\n"
        "public Vector3 offset = Vector3.up;\n"
        "public Color tint = Color.red;\n"
        "public Quaternion turn = Quaternion.Euler(0, 90, 0);\n"
        "public GameObject other;\n"
        "public Transform place;\n"
        "[SerializeField] private int secret = 7;\n"
        "private int hidden = 1;\n"
        "[NonSerialized] public int skipped = 1;\n"
        "public static int shared = 1;\n"
        "public readonly int fixed_one = 1;\n"
        "public int Property { get; set; }");

    const std::vector< Script_Field > & fields = world.cs.fields_of ("scripts/Fields.cs");

    std::string names;
    for (const Script_Field & field : fields) names += field.name + " ";

    CHECK (names == "open count speed title size offset tint turn other place secret ");

    using Kind = Script_Field::Kind;

    CHECK (fields[0].kind == Kind::toggle && fields[0].first == Script_Value{ true });
    CHECK (fields[1].kind == Kind::whole  && fields[1].first == Script_Value{ 3.0 });
    CHECK (fields[2].kind == Kind::number && fields[2].first == Script_Value{ 0.5 });
    CHECK (fields[3].first == Script_Value{ std::string("Puerta ñ") });
    CHECK (fields[5].first == Script_Value{ glm::vec3(0.f, 1.f, 0.f) });
    CHECK (fields[6].kind == Kind::color);
    CHECK (fields[7].kind == Kind::rotation);
    CHECK (fields[9].kind == Kind::object && fields[9].is_transform);
}

TEST (cs_values_are_set_saved_and_stay_after_a_reload)
{
    needs_dotnet ();

    Cs_World world;

    const std::string body =
        "public float speed = 1f;\n"
        "public string title = \"a\";\n"
        "public int count = 1;\n"
        "void Update() { transform.localPosition = new Vector3(speed, count, title.Length); }";

    world.folder.script ("Door", body);

    const Entity entity = world.named ("door");
    world.add (entity, "Door");

    // Before it runs.
    world.scene.set_property (entity, "scripts/Door.cs.speed", "5");
    world.frame ();
    CHECK (near (world.position (entity), { 5.f, 1.f, 1.f }));

    // While it runs.
    world.scene.set_property (entity, "scripts/Door.cs.title", "abc");
    world.frame ();
    CHECK (near (world.position (entity), { 5.f, 1.f, 3.f }));

    CHECK (contains (world.scene.get_property (entity, "scripts/Door.cs.speed"), "5"));

    // A new version of the file, in another thread, as the editor does it.
    world.folder.script ("Door", body + "\npublic float height = 2.5f;\nvoid LateUpdate() { transform.localScale = Vector3.one * height; }");

    bool loaded = false;

    for (int i = 0; i < 600 && !loaded; ++i)
    {
        loaded = !world.cs.reload_changed ().empty ();
        std::this_thread::sleep_for (std::chrono::milliseconds(50));
    }

    CHECK (loaded);
    world.frame ();

    CHECK (near (world.position (entity), { 5.f, 1.f, 3.f }));
    CHECK (near (world.registry.get< Transform >(entity).scale, glm::vec3(2.5f)));
}

TEST (a_field_of_an_object_is_loaded_and_saved_in_cs)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Pull",
        "public Transform target;\n"
        "public GameObject none;\n"
        "void Update() { target.position = Vector3.up; }");
    world.folder.write ("level.json",
        "{ \"entities\": [ { \"id\": 0, \"components\": { \"Name\": { \"value\": \"box\" }, \"Transform\": {} } },"
        " { \"id\": 1, \"components\": { \"Transform\": {}, \"Scripts\": [ { \"type\": \"scripts/Pull.cs\", \"target\": { \"entity\": 0 } } ] } } ] }");

    world.scene.load ("level.json");
    world.frame ();

    CHECK (near (world.position (world.scene.find ("box")), { 0.f, 1.f, 0.f }));

    world.scene.save ("copy.json");

    std::ifstream     file(world.folder.path / "assets/copy.json", std::ios::binary);
    const std::string saved { std::istreambuf_iterator< char >(file), std::istreambuf_iterator< char >() };

    CHECK (contains (saved, "\"target\"") && !contains (saved, "\"none\": {"));
}

TEST (a_project_with_accents_and_spaces_compiles)
{
    needs_dotnet ();

    Cs_World world ("genesis cs ñ á ");

    world.folder.script ("Mover", "void Update() { transform.Translate(nothing, 0f, 0f); }");

    Cs_Script & script = world.add (world.named ("box"), "Mover");
    world.frame ();

    CHECK (script.get_problem ().starts_with ("scripts/Mover.cs:6: "));
}

TEST (a_compile_error_keeps_the_last_good_one)
{
    needs_dotnet ();

    Cs_World world;

    std::vector< std::string > forgotten;
    world.cs.set_forget ([&] (const std::vector< std::string > & texts) { forgotten = texts; });

    world.folder.script ("Mover", "void Update() { transform.Translate(1f, 0f, 0f); }");

    const Entity entity = world.named ("box");
    Cs_Script &  script = world.add (entity, "Mover");
    world.frame ();

    world.folder.script ("Mover", "void Update() { transform.Translate(nothing, 0f, 0f); }");
    world.cs.finish ();
    world.frame ();

    CHECK (near (world.position (entity), { 2.f, 0.f, 0.f }));               // the old one goes on
    CHECK (world.cs.get_status () == "1 error in C#");
    CHECK (world.log.count ("scripts/Mover.cs:6: ") == 1);
    CHECK (world.log.count ("assets/scripts") == 0);                        // inside the assets, as they are written
    CHECK (contains (script.get_problem (), "scripts/Mover.cs:6: ") && contains (script.get_problem (), "(CS0103)"));

    world.folder.script ("Mover", "void Update() { transform.Translate(10f, 0f, 0f); }");
    world.cs.finish ();
    world.frame ();

    CHECK (forgotten.size () == 1 && contains (forgotten.front (), "CS0103"));
    CHECK (near (world.position (entity), { 12.f, 0.f, 0.f }));
    CHECK (script.get_problem ().empty ());
}

TEST (a_cs_exception_stops_one_object_only_and_says_its_line)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Fails",
        "public bool fail;\n"
        "void Update()\n"
        "{\n"
        "    if (fail) throw new InvalidOperationException(\"on purpose\");\n"
        "    transform.Translate(1f, 0f, 0f);\n"
        "}");

    const Entity bad = world.named ("bad"), good = world.named ("good"), also_bad = world.named ("also_bad");

    Cs_Script & script = world.add (bad, "Fails");
    world.add (good, "Fails");
    world.add (also_bad, "Fails");

    world.scene.set_property (bad,      "scripts/Fails.cs.fail", "true");
    world.scene.set_property (also_bad, "scripts/Fails.cs.fail", "true");

    for (int i = 0; i < 3; ++i) world.frame ();

    CHECK (script.is_stopped ());
    CHECK (near (world.position (good), { 3.f, 0.f, 0.f }));
    CHECK (world.log.count ("scripts/Fails.cs:9: InvalidOperationException: on purpose") == 1);
    CHECK (contains (script.get_problem (), "scripts/Fails.cs:9:"));
}

TEST (a_destroyed_object_is_null_in_cs)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Look",
        "GameObject coin;\n"
        "public int state;\n"
        "public int strict;\n"
        "void Start() { coin = GameObject.Find(\"coin\"); }\n"
        "void Update()\n"
        "{\n"
        "    if (strict == 1) coin.transform.position = Vector3.zero;\n"
        "    state = coin == null ? 2 : coin ? 1 : 0;\n"
        "}");

    const Entity coin = world.named ("coin"), looker = world.named ("looker");
    Cs_Script &  script = world.add (looker, "Look");

    world.frame ();
    CHECK (number (script, "state") == 1.0);

    world.registry.destroy (coin);
    world.frame ();
    CHECK (number (script, "state") == 2.0);

    world.scene.set_property (looker, "scripts/Look.cs.strict", "1");
    world.frame ();
    CHECK (script.is_stopped () && contains (script.get_problem (), "MissingReferenceException"));
}

TEST (the_world_of_a_cs_transform_follows_its_parents)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Child",
        "public Vector3 seen;\n"
        "public Vector3 looks;\n"
        "void Update()\n"
        "{\n"
        "    seen = transform.position;\n"
        "    looks = transform.forward;\n"
        "    transform.position = new Vector3(0f, 5f, 0f);\n"
        "}");

    const Entity parent = world.named ("parent"), child = world.named ("child");

    world.registry.get< Transform >(parent).position = { 1.f, 0.f, 0.f };
    world.registry.get< Transform >(parent).set_euler_degrees ({ 0.f, 90.f, 0.f });
    world.registry.get< Transform >(child).parent = parent;                             // `world` is not written yet
    world.registry.get< Transform >(child).position = { 0.f, 0.f, -2.f };

    Cs_Script & script = world.add (child, "Child");
    world.frame ();

    CHECK (near (std::get< glm::vec3 >(script.get_value ("seen")),  { -1.f, 0.f, 0.f }));
    CHECK (near (std::get< glm::vec3 >(script.get_value ("looks")), { -1.f, 0.f, 0.f }));
    CHECK (near (world.position (child), { 0.f, 5.f, -1.f }));
}

TEST (another_thread_cannot_touch_the_engine)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Threads",
        "public string said = \"\";\n"
        "void Start()\n"
        "{\n"
        "    var thread = new System.Threading.Thread(() => { try { transform.position = Vector3.one; } catch (Exception e) { said = e.Message; } Debug.Log(\"from a thread\"); });\n"
        "    thread.Start();\n"
        "    thread.Join();\n"
        "}");

    Cs_Script & script = world.add (world.named ("box"), "Threads");
    world.frame ();

    CHECK (contains (std::get< std::string >(script.get_value ("said")), "main thread"));
}

TEST (a_cs_file_without_its_class_says_so)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.write ("scripts/Door.cs", "public class Gate : Genesis.Behaviour { }\n");
    world.folder.write ("scripts/Helpers.cs", "public static class Helpers { }\n");

    Cs_Script & script = world.add (world.named ("door"), "Door");
    world.frame ();

    CHECK (contains (script.get_problem (), "There is no class Door"));
}

TEST (a_thousand_scripts_in_cs_and_in_lua)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Move", "void Update() { var p = transform.localPosition; p.x += Time.deltaTime; transform.localPosition = p; }");
    world.folder.write  ("scripts/move.lua", "local T = script ()\nfunction T:on_update (dt) local p = self.transform.position; self.transform.position = p + vec3 (dt, 0, 0) end\n");

    const auto measure = [&] (bool cs)
    {
        std::vector< Entity > made;

        for (int i = 0; i < 1000; ++i)
        {
            made.push_back (world.named ("m"));
            if (cs) world.add (made.back (), "Move");
            else    world.registry.add< Script_Component >(made.back ()).bind< Lua_Script >(world.lua, "scripts/move.lua");
        }

        for (int i = 0; i < 30; ++i) world.frame (0.001f);

        double best = 1e9;

        for (int i = 0; i < 100; ++i)
        {
            const auto start = std::chrono::steady_clock::now ();
            world.frame (0.001f);
            best = std::min (best, std::chrono::duration< double, std::milli >(std::chrono::steady_clock::now () - start).count ());
        }

        CHECK (std::abs (world.position (made.back ()).x - 0.13f) < 0.001f);

        for (const Entity entity : made) world.registry.destroy (entity);

        return best;
    };

    const double lua = measure (false);
    const double cs  = measure (true);

    std::printf ("         1000 updates, best of 100 frames: C# %.3f ms, Lua %.3f ms\n", cs, lua);
    CHECK (cs < 20.0);
}

// The API, from scripts in Tests/csharp ------------------------------------------------------------------------

namespace
{

    fs::path tests_in_cs () { return platform::get_executable ().parent_path () / "../../Tests/csharp"; }

    /// All of Tests/csharp in one folder: the first test that needs it compiles it, once for all of them.
    Cs_Folder & tests_folder ()
    {
        if (!fs::exists (tests_in_cs ())) SKIP ("the sources of the engine are not here");

        static Cs_Folder folder;
        static bool      filled = false;

        if (!std::exchange (filled, true)) fs::copy (tests_in_cs (), folder.path / "assets/scripts");

        return folder;
    }

    /// Frames of 0.1 seconds, with physics and events, until the script says it is done.
    void run_until_done (Cs_World & world, Cs_Script & script, int frames = 100)
    {
        for (int i = 0; i < frames && !script.is_stopped () && number (script, "done") != 1.0; ++i)
        {
            world.frame ();
            world.transforms.execute (0.1f);
            for (int step = 0; step < 6; ++step)
            {
                world.physics   .execute (1.f / 60.f);
                world.collisions.execute (1.f / 60.f);
            }

            world.events.dispatch ();
        }

        if (script.is_stopped ()) std::printf ("         %s\n", script.get_problem ().c_str ());

        CHECK (!script.is_stopped ());
        CHECK (number (script, "done") == 1.0);
    }

}

TEST (cs_vectors_quaternions_and_mathf)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    run_until_done (world, world.add (world.named ("box"), "Maths"));
}

TEST (cs_coroutines_invoke_and_async)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    world.named ("victim");

    run_until_done (world, world.add (world.named ("box"), "Waits"));
}

TEST (cs_objects_components_prefabs_messages_and_events)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    fs::create_directories (world.folder.path / "assets/prefabs");
    world.folder.write ("prefabs/coin.json", "{ \"entities\": [ { \"id\": 0, \"components\": { \"Name\": { \"value\": \"coin\" }, \"Transform\": {} } } ] }");

    for (const char * name : { "box", "child", "shelf" }) world.named (name);

    run_until_done (world, world.add (world.named ("tester"), "Objects"));
}

TEST (cs_physics_queries_bodies_triggers_and_collisions)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    const Entity floor = world.named ("floor"), hoop = world.named ("hoop"), ball = world.named ("ball");

    world.registry.add< Box_Collider >(floor).half_extents = { 5.f, 0.5f, 5.f };

    Box_Collider & ring = world.registry.add< Box_Collider >(hoop);
    ring.half_extents = { 1.f, 0.2f, 1.f };
    ring.is_trigger   = true;
    ring.is_static    = true;
    world.registry.get< Transform >(hoop).position = { 0.f, 3.f, 0.f };

    world.registry.add< Box_Collider >(ball);
    world.registry.add< Rigid_Body   >(ball);
    world.registry.get< Transform    >(ball).position = { 0.f, 6.f, 0.f };

    world.transforms.execute (0.1f);
    world.physics.execute (0.f);                           // the solids have to exist for the first ray

    run_until_done (world, world.add (ball, "Bodies"));
}

TEST (cs_reads_keys_and_mouse)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    Cs_Script & script = world.add (world.named ("box"), "Keys");

    world.frame ();

    Input_Tester::next_all (world.input, SDL_SCANCODE_W, true, { 10, 0 });
    world.frame ();

    Input_Tester::next_all (world.input, SDL_SCANCODE_UNKNOWN, false, { 0, 0 });
    world.frame ();

    CHECK (!script.is_stopped ());
    CHECK (number (script, "done") == 1.0);
}

// The three scripts of the demo, and the two languages together ------------------------------------------------

namespace
{

    /// What the demo does with its door, pickup and sentry, one line for each frame.
    std::vector< glm::vec4 > play_the_demo (bool cs)
    {
        const fs::path demo = platform::get_executable ().parent_path () / "../../Game/assets/scripts";

        if (!fs::exists (demo) || !fs::exists (tests_in_cs ())) SKIP ("the sources of the engine are not here");

        Cs_World world;

        for (const char * name : { "prefabs", "sounds" }) fs::create_directories (world.folder.path / "assets" / name);

        world.folder.write ("prefabs/orb_burst.json", "{ \"entities\": [ { \"id\": 0, \"components\": { \"Name\": { \"value\": \"burst\" }, \"Transform\": {} } } ] }");
        world.folder.write ("sounds/knock.wav", "not read without audio");
        world.folder.write ("sounds/orb.wav",   "not read without audio");

        for (const char * name : { "Door", "Pickup", "Sentry" })
        {
            std::string lua = name;
            lua[0] = char(std::tolower (lua[0]));

            if (cs) fs::copy_file (tests_in_cs () / (std::string(name) + ".cs"), world.folder.path / "assets/scripts" / (std::string(name) + ".cs"));
            else    fs::copy_file (demo / (lua + ".lua"), world.folder.path / "assets/scripts" / (lua + ".lua"));
        }

        const auto script = [cs] (const std::string & lua, const std::string & name, const std::string & values)
        {
            return "\"Scripts\": [ { \"type\": \"scripts/" + (cs ? name + ".cs" : lua + ".lua") + "\"" + values + " } ]";
        };

        world.folder.write ("level.json",
            "{ \"entities\": [ "
            "{ \"id\": 0, \"components\": { \"Name\": { \"value\": \"panel\" }, \"Transform\": { \"position\": [20, 1, 0] } } },"
            "{ \"id\": 1, \"components\": { \"Name\": { \"value\": \"zone\" }, \"Transform\": { \"position\": [20, 0, 0] }, " + script ("door", "Door", ", \"door\": { \"entity\": 0 }") + " } },"
            "{ \"id\": 2, \"components\": { \"Name\": { \"value\": \"coin\" }, \"Transform\": { \"position\": [30, 1, 0] }, " + script ("pickup", "Pickup", "") + " } },"
            "{ \"id\": 3, \"components\": { \"Name\": { \"value\": \"Player\" }, \"Transform\": { \"position\": [0, 0, 30] }, \"Box_Collider\": {} } },"
            "{ \"id\": 4, \"components\": { \"Name\": { \"value\": \"sentry\" }, \"Transform\": {}, " + script ("sentry", "Sentry", "") + " } } ] }");

        world.scene.load ("level.json");

        const auto named = [&world] (const std::string & wanted)
        {
            Entity found = null_entity;
            world.registry.view< Name >().each ([&] (Entity entity, const Name & name) { if (name.value == wanted) found = entity; });
            return found;
        };

        const Entity panel = named ("panel"), zone = named ("zone"), coin = named ("coin"), player = named ("Player"), sentry = named ("sentry");

        std::vector< glm::vec4 > seen;

        for (int frame = 0; frame < 100; ++frame)
        {
            if (frame == 10) world.events.publish (Trigger_Enter{ zone, player });
            if (frame == 30) world.events.publish (Trigger_Exit { zone, player });
            if (frame == 40) world.events.publish (Trigger_Enter{ coin, player });
            if (frame == 60) world.registry.get< Transform >(player).position = { 0.f, 0.f, -3.f };

            world.transforms.execute (0.1f);
            world.physics   .execute (0.f);
            world.frame ();
            world.events.dispatch ();

            const glm::vec3 at     = world.position (sentry);
            const Entity    burst  = named ("burst");
            const float     turned = world.registry.valid (coin) ? world.registry.get< Transform >(coin).rotation.y : -9.f;

            seen.emplace_back (world.position (panel).y, turned, at.x, at.z);
            seen.emplace_back (world.registry.valid (coin) ? 1.f : 0.f, burst == null_entity ? 0.f : world.position (burst).x, 0.f, 0.f);
        }

        CHECK (!world.log.count ("Script: scripts/"));
        CHECK (world.log.count ("picked up:") == 1);

        return seen;
    }

}

TEST (the_demo_scripts_in_cs_behave_as_in_lua)
{
    needs_dotnet ();

    const std::vector< glm::vec4 > lua = play_the_demo (false);
    const std::vector< glm::vec4 > cs  = play_the_demo (true);

    float worst = 0.f;
    int   where = 0;

    for (std::size_t i = 0; i < std::min (lua.size (), cs.size ()); ++i)
    {
        const float apart = glm::length (lua[i] - cs[i]);
        if (apart > worst) worst = apart, where = int(i / 2);
    }

    if (worst >= 0.01f) std::printf ("         apart by %.3f in frame %d\n", worst, where);

    CHECK (lua.size () == 200 && cs.size () == 200);
    CHECK (worst < 0.01f);

    // And something did happen: the door went down and up, the coin went, the sentry walked and then stopped close.
    CHECK (cs[2 * 29].x < -0.5f && std::abs (cs.back ().x) < 1.f);
    CHECK (cs[2 * 45 + 1].x == 0.f && cs[2 * 45 + 1].y > 29.f);
    CHECK (std::abs (cs[2 * 20].z) > 1.f);
}

TEST (cs_and_lua_send_messages_and_events_to_each_other)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Talker",
        "public string heard = \"\";\n"
        "void Answer(string text, int number) { heard += text + number; }\n"
        "void Start()\n"
        "{\n"
        "    Events.On(\"from_lua\", e => heard += \"|\" + e.Get<string>(\"word\") + e.Get<int>(\"count\"));\n"
        "    SendMessage(\"ask\", \"cs\", 7, Vector3.up);\n"
        "}\n"
        "void Update() { if (Time.frameCount == 3) Events.Publish(\"from_cs\", (\"word\", \"yes\")); }");

    world.folder.write ("scripts/listener.lua",
        "local L = script ()\n"
        "L.got = \"\"\n"
        "function L:on_create () self:on (\"from_cs\", function (event) self.got = self.got .. \"|\" .. event.word end) end\n"
        "function L:ask (text, number, up)\n"
        "    self.got = self.got .. text .. number .. math.floor (up.y)\n"
        "    self.entity:send (\"Answer\", \"lua\", 8)\n"
        "end\n"
        "function L:on_update () if not self.sent then self.sent = true; publish (\"from_lua\", { word = \"hi\", count = 2 }) end end\n");

    const Entity both = world.named ("both");

    world.registry.add< Script_Component >(both).bind< Lua_Script >(world.lua, "scripts/listener.lua");
    Cs_Script &  talker   = world.add (both, "Talker");
    Lua_Script & listener = *static_cast< Lua_Script * >(world.registry.get< Script_Component >(both).scripts[0].get ());

    for (int i = 0; i < 5; ++i)
    {
        world.frame ();
        world.events.dispatch ();
    }

    CHECK (!talker.is_stopped ());
    CHECK (std::get< std::string >(talker.get_value ("heard")).find ("lua8") != std::string::npos);
    CHECK (std::get< std::string >(listener.get_value ("got")) == "cs71|yes");
}

TEST (the_usual_cs_calls_leave_no_garbage)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    world.registry.add< Box_Collider >(world.named ("floor")).half_extents = { 5.f, 0.5f, 5.f };
    world.transforms.execute (0.1f);
    world.physics.execute (0.f);

    run_until_done (world, world.add (world.named ("box"), "Garbage"));

    for (const std::string & line : world.log.lines) if (contains (line, "garbage of")) std::printf ("         %s\n", line.c_str ());
}

TEST (errors_in_coroutines_awaits_and_events_say_their_line)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Waiter",                              // the body starts in line 6
        "System.Collections.IEnumerator Start() { yield return null; throw new Exception(\"in a coroutine\"); }");
    world.folder.script ("Awaiter",
        "async void Start() { await System.Threading.Tasks.Task.Yield(); throw new Exception(\"after an await\"); }\n"
        "void Update() { transform.Translate(1f, 0f, 0f); }");
    world.folder.script ("Hearer",
        "void Start() { Events.On(\"ping\", e => throw new Exception(\"in an event\")); Events.Publish(\"ping\"); }\n"
        "void Update() { transform.Translate(1f, 0f, 0f); }");

    const Entity waiter = world.named ("waiter"), awaiter = world.named ("awaiter"), hearer = world.named ("hearer");

    Cs_Script & stops = world.add (waiter, "Waiter");
    world.add (awaiter, "Awaiter");
    world.add (hearer,  "Hearer");

    for (int i = 0; i < 4; ++i)
    {
        world.frame ();
        world.events.dispatch ();
    }

    // A coroutine stops its script; what comes from elsewhere is only said.
    CHECK (stops.is_stopped () && contains (stops.get_problem (), "scripts/Waiter.cs:6:"));
    CHECK (world.log.count ("scripts/Awaiter.cs:6: Exception: after an await") == 1);
    CHECK (world.log.count ("scripts/Hearer.cs:6: Exception: in an event") == 1);
    CHECK (near (world.position (awaiter), { 4.f, 0.f, 0.f }) && near (world.position (hearer), { 4.f, 0.f, 0.f }));
}

TEST (cs_animation_sound_scripts_added_and_scenes)
{
    needs_dotnet ();

    Cs_World world { tests_folder () };

    const fs::path demo = platform::get_executable ().parent_path () / "../../Game/assets/animations/fox.json";

    if (!fs::exists (demo)) SKIP ("the sources of the engine are not here");

    for (const char * name : { "animations", "sounds" }) fs::create_directories (world.folder.path / "assets" / name);

    fs::copy_file (demo, world.folder.path / "assets/animations/fox.json");
    fs::copy_file (demo.parent_path () / "../sounds/knock.wav", world.folder.path / "assets/sounds/knock.wav");
    world.folder.write ("next.json", "{ \"entities\": [ { \"id\": 0, \"components\": { \"Name\": { \"value\": \"arrived\" }, \"Transform\": {} } } ] }");

    world.named ("fox");
    world.add (world.named ("tester"), "Others");

    for (int i = 0; i < 5; ++i) world.frame ();

    bool arrived = false;
    world.registry.view< Name >().each ([&] (Entity, const Name & name) { arrived |= name.value == "arrived"; });

    for (const std::string & line : world.log.lines) if (contains (line, "check failed") || contains (line, "Exception")) std::printf ("         %s\n", line.c_str ());

    CHECK (arrived);
}

TEST (cs_hears_clicks_bars_and_animation_marks)
{
    needs_dotnet ();

    Cs_World world;

    world.folder.script ("Hears",
        "public string heard = \"\";\n"
        "void OnClick() => heard += \"click \";\n"
        "void OnChanged(float value) => heard += value == 0.5f ? \"half \" : \"other \";\n"
        "void OnAnimationEvent(string name) => heard += name;");

    const Entity button = world.named ("button");
    Cs_Script &  script = world.add (button, "Hears");

    world.frame ();                                        // nothing is told before the scripts are compiled

    world.events.publish (Ui_Clicked{ button, "go" });
    world.events.publish (Ui_Changed{ button, 0.5f });
    world.events.publish (Animation_Event{ button, "step", "Move" });
    world.events.dispatch ();

    const std::string heard = std::get< std::string >(script.get_value ("heard"));

    // The bus does not say which kind of event goes first.
    CHECK (contains (heard, "click ") && contains (heard, "half ") && contains (heard, "step"));
}
