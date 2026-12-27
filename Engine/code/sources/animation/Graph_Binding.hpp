// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

// Private to the engine's sources: what a graph needs of one model, found once.

#include "animation/Animation_Player.hpp"

#include <memory>
#include <string>
#include <vector>

namespace engine
{

    struct Graph_Binding
    {
        /// Sorted by `at`. Its events are sorted too.
        struct Clip
        {
            const Animation_Clip * clip   = nullptr;
            float                  at     = 0.f;
            float                  offset = 0.f;

            std::vector< const Animation_Graph::Event * > events;
        };

        struct State
        {
            std::vector< Clip > clips;                      // only the ones that the model has
            int                 parameter       = -1;
            float               speed           = 1.f;
            int                 speed_parameter = -1;
            bool                loops           = true;
        };

        struct Condition  { int parameter; Animation_Graph::Test test; float value; };
        struct Transition { int from, to; float fade, after; std::vector< Condition > conditions; };     // from -1: any

        struct Layer
        {
            std::vector< float >      mask;                 // of the nodes; empty: all
            float                     weight           = 1.f;
            int                       weight_parameter = -1;
            int                       first            = 0;
            std::vector< State >      states;
            std::vector< Transition > transitions;          // those of any state first
        };

        /// Three nodes that bend like an arm; -1 when the model has not got them.
        struct Limb { int start = -1, middle = -1, end = -1; };

        std::vector< Limb > feet;
        Limb                left_hand, right_hand;
        std::vector< int >  look;                           // from the body to the head
        int                 hips = -1;                      // what all the feet hang from

        std::shared_ptr< const Animation_Graph > graph;
        std::shared_ptr< const Model >           model;
        unsigned                                 version = 0;
        std::vector< Layer >                     layers;
    };

}
