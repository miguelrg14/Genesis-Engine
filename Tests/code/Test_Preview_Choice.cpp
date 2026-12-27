// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// What the preview of the animation window plays.

#include "Test_Framework.hpp"

#include <animation/Model.hpp>
#include <editor/Preview_Choice.hpp>

using namespace engine;

namespace
{

    using Kind = Preview_Choice::Kind;

    Animation_Graph fox ()
    {
        Animation_Graph graph;

        graph.parameters = { { "speed", Animation_Graph::Kind::number, 0.f } };

        Animation_Graph::Layer body;
        body.name   = "Body";
        body.first  = "Rest";
        body.states = { { .name = "Rest", .clips = { { "Survey" } } },
                        { .name = "Move", .clips = { { "Walk", 2.f }, { "Run", 7.f } }, .parameter = "speed" } };
        body.transitions = { { .from = "Rest", .to = "Move" } };

        graph.layers = { body };

        return graph;
    }

}

TEST (the_preview_says_what_it_plays)
{
    CHECK (what_is_played ({}) == "Whole graph");
    CHECK (what_is_played ({ Kind::state, "Body", "Move" }) == "State: Move");
    CHECK (what_is_played ({ Kind::clip,  "",     "Run"  }) == "Clip: Run");
}

TEST (the_preview_plays_the_chosen_clip_or_state_alone)
{
    const Animation_Graph graph = fox ();

    const Animation_Graph clip = graph_to_play (graph, { Kind::clip, "", "Run" });

    CHECK (clip.layers.size () == 1 && clip.layers[0].states.size () == 1);
    CHECK (clip.layers[0].first == "Run" && clip.layers[0].states[0].clips[0].clip == "Run");
    CHECK (clip.layers[0].transitions.empty ());

    // A state without its arrows, so that it does not leave; its blend still looks at the value.
    const Animation_Graph state = graph_to_play (graph, { Kind::state, "Body", "Move" });

    CHECK (state.layers[0].first == "Move" && state.layers[0].states.size () == 1);
    CHECK (state.layers[0].states[0].parameter == "speed");
    CHECK (state.layers[0].transitions.empty ());
    CHECK (state.parameters.size () == 1);

    CHECK (graph_to_play (graph, {}).layers[0].transitions.size () == 1);
}

TEST (a_choice_that_is_gone_goes_back_to_the_whole_graph)
{
    const Animation_Graph graph = fox ();

    Model model;
    model.clips.resize (1);
    model.clips[0].name = "Run";

    const Preview_Choice clip { Kind::clip, "", "Run" }, state { Kind::state, "Body", "Move" };

    CHECK (keep_valid (clip,  graph, &model) == clip);
    CHECK (keep_valid (state, graph, &model) == state);
    CHECK (keep_valid ({ Kind::clip,  "",     "Jump" }, graph, &model).kind == Kind::graph);
    CHECK (keep_valid ({ Kind::state, "Head", "Move" }, graph, &model).kind == Kind::graph);
    CHECK (keep_valid (clip, graph, nullptr).kind == Kind::graph);
}

TEST (a_value_that_only_moves_arrows_shows_the_whole_graph)
{
    const Preview_Choice state { Kind::state, "Body", "Move" }, clip { Kind::clip, "", "Run" };

    CHECK (after_a_value (state, Animation_Graph::Kind::number) == state);
    CHECK (after_a_value (state, Animation_Graph::Kind::trigger).kind == Kind::graph);
    CHECK (after_a_value (clip,  Animation_Graph::Kind::number).kind == Kind::graph);
}

TEST (a_blend_shows_the_clip_that_weighs_most)
{
    const Animation_Graph graph = fox ();

    CHECK (heaviest_clip (graph.layers[0].states[1], 0.f) == "Walk");
    CHECK (heaviest_clip (graph.layers[0].states[1], 6.f) == "Run");
    CHECK (heaviest_clip ({}, 1.f).empty ());
}
