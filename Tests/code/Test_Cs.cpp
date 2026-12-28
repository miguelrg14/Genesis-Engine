// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Scripts in C#. Those that need the .NET SDK go through the real compiler, and are skipped without it.

#include "Test_Framework.hpp"

#include <components.hpp>
#include <core/Code_Place.hpp>
#include <core/Input.hpp>
#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <editor/Asset_Files.hpp>
#include <resources/Resource_Manager.hpp>
#include <scene/Scene.hpp>
#include <scene/Type_Registry.hpp>
#include <scripting/Cs_Runtime.hpp>
#include <scripting/Cs_Script.hpp>
#include <scripting/Cs_Tools.hpp>
#include <scripting/Lua_Runtime.hpp>
#include <scripting/Lua_Script.hpp>
#include <scripting/Script_Component.hpp>
#include <systems/Script_System.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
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
        Cs_Folder     folder;
        Lua_Runtime   lua { folder.root () };
        Cs_Runtime    cs  { folder.root () };            // before the registry, as in Application
        Event_Bus     events;
        Registry      registry;
        Type_Registry types;
        Resource_Manager resources { folder.root () };
        Scene         scene { registry, events, types, &resources };
        Input         input;
        Script_System scripts { registry, events, input, nullptr, &resources };

        explicit Cs_World (const std::string & folder_name = "genesis cs ")
        :
            folder (folder_name)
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
            cs .connect (registry, scene);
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
    std::ifstream file(platform::get_executable ().parent_path () / "../../Scripting/Generated/Native.g.cs", std::ios::binary);

    if (!file) SKIP ("the sources of the engine are not here");

    std::string there { std::istreambuf_iterator< char >(file), std::istreambuf_iterator< char >() };
    std::string here = write_native_bindings ();

    std::erase (there, '\r');
    std::erase (here,  '\r');

    // If it fails: Genesis_Engine_Tests.exe --write-bindings Scripting
    CHECK (there == here);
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
