// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Preview_Choice.hpp"

#include "animation/Model.hpp"

#include <cmath>

namespace engine
{

    namespace
    {

        const Animation_Graph::State * find_state (const Animation_Graph & graph, const Preview_Choice & choice, const Animation_Graph::Layer * * of_layer = nullptr)
        {
            for (const Animation_Graph::Layer & layer : graph.layers)
            {
                if (layer.name != choice.layer) continue;

                for (const Animation_Graph::State & state : layer.states)
                {
                    if (state.name != choice.name) continue;

                    if (of_layer) *of_layer = &layer;
                    return &state;
                }
            }

            return nullptr;
        }

    }

    std::string what_is_played (const Preview_Choice & choice)
    {
        switch (choice.kind)
        {
            case Preview_Choice::Kind::state: return "State: " + choice.name;
            case Preview_Choice::Kind::clip:  return "Clip: "  + choice.name;
            case Preview_Choice::Kind::graph: break;
        }

        return "Whole graph";
    }

    Preview_Choice keep_valid (const Preview_Choice & choice, const Animation_Graph & graph, const Model * model)
    {
        if (choice.kind == Preview_Choice::Kind::state && find_state (graph, choice))       return choice;
        if (choice.kind == Preview_Choice::Kind::clip  && model && model->find_clip (choice.name)) return choice;

        return {};
    }

    Animation_Graph graph_to_play (const Animation_Graph & graph, const Preview_Choice & choice)
    {
        if (choice.kind == Preview_Choice::Kind::graph) return graph;

        Animation_Graph made;

        made.model      = graph.model;
        made.parameters = graph.parameters;
        made.events     = graph.events;

        Animation_Graph::Layer layer;

        if (choice.kind == Preview_Choice::Kind::clip)
        {
            layer.name   = "Clip";
            layer.states = { { .name = choice.name, .clips = { { choice.name } } } };
        }
        else
        {
            const Animation_Graph::Layer * from  = nullptr;
            const Animation_Graph::State * state = find_state (graph, choice, &from);

            if (!state) return graph;

            layer.name   = from->name;
            layer.bones  = from->bones;
            layer.states = { *state };
        }

        layer.first = layer.states.front ().name;
        made.layers = { std::move(layer) };

        return made;
    }

    Preview_Choice after_a_value (const Preview_Choice & choice, Animation_Graph::Kind kind)
    {
        if (choice.kind == Preview_Choice::Kind::state && kind == Animation_Graph::Kind::number) return choice;

        return {};
    }

    std::string heaviest_clip (const Animation_Graph::State & state, float value)
    {
        const Animation_Graph::Clip_Place * nearest = nullptr;

        for (const Animation_Graph::Clip_Place & place : state.clips)
        {
            if (!nearest || std::abs (place.at - value) < std::abs (nearest->at - value)) nearest = &place;
        }

        return nearest ? nearest->clip : std::string{};
    }

}
