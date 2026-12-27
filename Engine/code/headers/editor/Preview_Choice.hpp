// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "animation/Animation_Graph.hpp"

#include <string>

/// What the preview of the animation window plays: the whole graph, one of its states or one clip of
/// the model. Decided here, without the window, so that it can be tested.
namespace engine
{

    struct Model;

    struct Preview_Choice
    {
        enum class Kind { graph, state, clip };

        Kind        kind = Kind::graph;
        std::string layer;                                  // of the state
        std::string name;                                   // of the state or the clip

        bool operator == (const Preview_Choice & ) const = default;
    };

    /// "Whole graph", "State: Move" or "Clip: Run".
    std::string what_is_played (const Preview_Choice & choice);

    /// The choice, or the whole graph if what it names is gone.
    Preview_Choice keep_valid (const Preview_Choice & choice, const Animation_Graph & graph, const Model * model);

    /// A graph with only that state or clip, so that the same player plays the three kinds. A state keeps
    /// the bones of its layer and loses its arrows. For the whole graph, a copy of it.
    Animation_Graph graph_to_play (const Animation_Graph & graph, const Preview_Choice & choice);

    /// A new value is wanted on screen: one clip does not look at any, and a toggle or a trigger only
    /// moves arrows, so the choice goes back to the whole graph.
    Preview_Choice after_a_value (const Preview_Choice & choice, Animation_Graph::Kind kind);

    /// The clip of a state that weighs most with that value of its parameter. Empty if it has none.
    std::string heaviest_clip (const Animation_Graph::State & state, float value);

}
