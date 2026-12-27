// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// What the editor does with the graphs: steps to undo, saving and reading again.

#include "Test_Framework.hpp"

#include <editor/Animation_History.hpp>
#include <editor/Asset_List.hpp>
#include <resources/Resource_Manager.hpp>

#include <SDL_log.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace engine;

namespace fs = std::filesystem;

namespace
{

    constexpr const char * path = "animations/a.json";

    /// The mistakes made on purpose are kept quiet: MSBuild takes a line with "ERROR:" for one of its own.
    struct Silence
    {
        SDL_LogOutputFunction before      = nullptr;
        void                * before_data = nullptr;

        Silence ()
        {
            SDL_LogGetOutputFunction (&before, &before_data);
            SDL_LogSetOutputFunction ([] (void * , int, SDL_LogPriority, const char * ) {}, nullptr);
        }

        Silence (const Silence & ) = delete;
       ~Silence () { SDL_LogSetOutputFunction (before, before_data); }
    };

    struct Folder
    {
        fs::path at = fs::temp_directory_path () / ("genesis_history_" + std::to_string (std::chrono::steady_clock::now ().time_since_epoch ().count ()));

        Folder () { fs::create_directories (at / "animations"); }
       ~Folder () { std::error_code error; fs::remove_all (at, error); }

        void write (const std::string & file, const std::string & text) const { std::ofstream (at / file, std::ios::binary) << text; }

        std::string read (const std::string & file) const
        {
            std::ifstream input (at / file, std::ios::binary);
            return { std::istreambuf_iterator< char >(input), {} };
        }

        std::string root () const { return at.generic_string () + "/"; }
    };

    std::string text_with (const char * state, float speed = 1.f)
    {
        Animation_Graph graph;

        graph.model  = "models/a.glb";
        graph.layers = { { .name = "Body", .first = state, .states = { { .name = state, .speed = speed } } } };

        return to_text (graph);
    }

    /// The parts of the editor that a step to undo has of the graphs.
    struct History
    {
        Animation_Texts current, saved, before_playing, step;

        std::array< Animation_Texts *, 4 > all () { return { &current, &saved, &before_playing, &step }; }
    };

}

TEST (loading_a_graph_is_not_a_change)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    resources.animation (path);
    adopt_animations (resources, history.all ());

    CHECK (history.current == resources.animations_to_text ());
    CHECK (history.current == history.saved);
    CHECK (history.current == history.step);
}

TEST (undo_brings_back_a_graph)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    const auto graph = resources.animation (path);

    // Changed in the frame in which it was loaded, before anybody adopted it.
    graph->layers[0].states[0].speed = 2.f;
    adopt_animations (resources, history.all ());

    history.current = resources.animations_to_text ();
    CHECK (history.current != history.saved);

    const unsigned version = graph->version;

    resources.animations_from_text (history.step);

    CHECK (resources.animation (path) == graph);
    CHECK (graph->layers[0].states[0].speed == 1.f);
    CHECK (graph->version > version);
}

TEST (stop_forgets_what_was_changed_while_playing)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    const auto graph = resources.animation (path);       // for the first time while playing
    graph->layers[0].states[0].speed = 3.f;

    adopt_animations               (resources, history.all ());
    resources.animations_from_text (history.before_playing);

    CHECK (graph->layers[0].states[0].speed == 1.f);

    graph->layers[0].states[0].speed = 4.f;
    resources.discard_animations ();

    CHECK (graph->layers[0].states[0].speed == 1.f);
}

TEST (saving_writes_only_what_changed)
{
    Folder folder;

    // Written by hand: saving must not put it in order while nothing changes.
    const std::string by_hand = "{\"format\":1,\"layers\":[{\"name\":\"Body\",\"states\":[{\"name\":\"Rest\"}]}]}";

    folder.write (path, by_hand);
    folder.write ("animations/broken.json", "{ \"format\": ");

    Resource_Manager resources (folder.root ());

    const auto graph = resources.animation (path);

    Silence silence;

    const auto broken = resources.animation ("animations/broken.json");
    broken->layers.push_back ({ .name = "Body" });

    resources.save_animations ();

    CHECK (folder.read (path) == by_hand);
    CHECK (folder.read ("animations/broken.json") == "{ \"format\": ");

    graph->layers[0].weight = 0.5f;
    resources.save_animations ();

    CHECK (folder.read (path) == to_text (*graph));
    CHECK (resources.reload_animations ().empty ());        // its own writing is not a change from outside
}

TEST (a_graph_changed_outside_is_read_again)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    const auto graph = resources.animation (path);
    adopt_animations (resources, history.all ());

    folder.write (path, text_with ("Other"));
    reload_animations (resources, history.saved, history.all ());

    CHECK (resources.animation (path) == graph);
    CHECK (graph->layers[0].states[0].name == "Other");
    CHECK (history.step == resources.animations_to_text ());
    CHECK (history.current == history.saved);
}

TEST (changes_that_are_not_saved_stay_when_the_file_changes_outside)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    const auto graph = resources.animation (path);
    adopt_animations (resources, history.all ());

    graph->layers[0].states[0].speed = 2.f;
    history.current = resources.animations_to_text ();

    folder.write (path, text_with ("Other"));

    Silence silence;
    reload_animations (resources, history.saved, history.all ());

    CHECK (graph->layers[0].states[0].name  == "Rest");
    CHECK (graph->layers[0].states[0].speed == 2.f);
    CHECK (history.saved[path] == text_with ("Other"));
    CHECK (history.current != history.saved);

    resources.save_animations ();
    CHECK (folder.read (path) == to_text (*graph));
}

TEST (a_graph_that_was_missing_or_broken_is_read_when_it_is_right)
{
    Folder folder;
    Silence silence;

    Resource_Manager resources (folder.root ());
    History          history;

    const auto graph = resources.animation (path);
    CHECK (!graph->problem.empty ());

    folder.write (path, text_with ("Rest"));
    reload_animations (resources, history.saved, history.all ());

    CHECK (graph->problem.empty ());
    CHECK (graph->layers.size () == 1);

    folder.write (path, "nothing");
    reload_animations (resources, history.saved, history.all ());

    CHECK (!graph->problem.empty ());
    CHECK (graph->layers.size () == 1);                     // what was playing goes on
    CHECK (history.saved.empty () && history.step.empty ());

    resources.save_animations ();
    CHECK (folder.read (path) == "nothing");
}

TEST (moving_files_moves_the_graphs_of_the_steps)
{
    Folder folder;
    folder.write (path, text_with ("Rest"));

    Resource_Manager resources (folder.root ());
    History          history;

    resources.animation (path);
    adopt_animations (resources, history.all ());

    resources.move_file (path, "animations/b.json");

    for (Animation_Texts * texts : history.all ()) move_animations (*texts, path, "animations/b.json", false);

    CHECK (history.current == resources.animations_to_text ());
    CHECK (resources.reload_animations ().empty ());

    fs::create_directories (folder.at / "models");
    folder.write ("models/a.glb", "");

    resources.move_file ("models/a.glb", "models/c.glb");

    for (Animation_Texts * texts : history.all ()) move_animations (*texts, "models/a.glb", "models/c.glb", false);

    CHECK (history.current == resources.animations_to_text ());
    CHECK (history.current.at ("animations/b.json").find ("models/c.glb") != std::string::npos);
    CHECK (resources.reload_animations ().empty ());
}

TEST (the_graph_of_the_fox_is_written_as_it_is)
{
    std::ifstream input (fs::path(__FILE__).parent_path () / "../../Game/assets/animations/fox.json", std::ios::binary);

    std::string text { std::istreambuf_iterator< char >(input), {} };
    text.erase (std::remove (text.begin (), text.end (), '\r'), text.end ());       // Git may add them

    CHECK (!text.empty ());
    CHECK (to_text (graph_from_text (text)) == text);
}

TEST (the_assets_know_an_animation_and_a_new_one_writes_over_nothing)
{
    CHECK (asset_type_of ("animations/a.json") == Asset_Type::animation);
    CHECK (asset_type_of ("scenes/a.json")     != Asset_Type::animation);

    Folder folder;
    folder.write (path, "mine");

    Resource_Manager resources (folder.root ());

    bool refused = false;

    try                                      { create_animation (resources, path, "models/Fox.glb"); }
    catch (const std::runtime_error & )      { refused = true; }

    CHECK (refused && folder.read (path) == "mine");
}
