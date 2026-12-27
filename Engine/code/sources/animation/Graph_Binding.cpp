// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Graph_Binding.hpp"

#include <algorithm>
#include <utility>

namespace engine
{

    namespace
    {

        using Graph = Animation_Graph;

        template< typename List >
        int index_of (const List & list, const std::string & name)
        {
            for (std::size_t i = 0; i < list.size (); ++i) if (list[i].name == name) return int(i);
            return -1;
        }

        /// 1 for the bones named and all under them.
        std::vector< float > mask_of (const Skeleton & skeleton, const std::vector< std::string > & bones)
        {
            if (bones.empty ()) return {};

            std::vector< float > mask (skeleton.parents.size (), 0.f);

            for (const std::string & bone : bones) if (const int node = find_node (skeleton, bone); node >= 0) mask[std::size_t(node)] = 1.f;

            // A parent always comes before its children.
            for (std::size_t i = 0; i < mask.size (); ++i) if (skeleton.parents[i] >= 0 && mask[std::size_t(skeleton.parents[i])] > 0.f) mask[i] = 1.f;

            return mask;
        }

        /// The named node, its parent and its grandparent.
        Graph_Binding::Limb limb_of (const Skeleton & skeleton, const std::string & name)
        {
            const int end    = find_node (skeleton, name);
            const int middle = end    >= 0 ? skeleton.parents[std::size_t(end)]    : -1;
            const int start  = middle >= 0 ? skeleton.parents[std::size_t(middle)] : -1;

            return start >= 0 ? Graph_Binding::Limb{ start, middle, end } : Graph_Binding::Limb{};
        }

        /// The nearest node that all the limbs hang from, or -1.
        int common_of (const Skeleton & skeleton, const std::vector< Graph_Binding::Limb > & limbs)
        {
            if (limbs.empty ()) return -1;

            const auto hangs_from = [&] (int node, int above)
            {
                while (node >= 0 && node != above) node = skeleton.parents[std::size_t(node)];
                return node == above;
            };

            int node = skeleton.parents[std::size_t(limbs.front ().start)];

            while (node >= 0 && !std::ranges::all_of (limbs, [&] (const Graph_Binding::Limb & limb) { return hangs_from (limb.start, node); }))
            {
                node = skeleton.parents[std::size_t(node)];
            }

            return node;
        }

        Graph_Binding::State bind_state (const Graph & graph, const Graph::State & state, const Model & model)
        {
            Graph_Binding::State bound;

            bound.parameter       = index_of (graph.parameters, state.parameter);
            bound.speed           = state.speed;
            bound.speed_parameter = index_of (graph.parameters, state.speed_parameter);
            bound.loops           = state.loops;

            for (const Graph::Clip_Place & place : state.clips)
            {
                const Animation_Clip * clip = model.find_clip (place.clip);

                if (!clip) continue;

                Graph_Binding::Clip one { clip, place.at, place.offset, {} };

                for (const Graph::Event & event : graph.events) if (event.clip == place.clip) one.events.push_back (&event);

                std::ranges::stable_sort (one.events, {}, &Graph::Event::at);

                bound.clips.push_back (std::move(one));
            }

            std::ranges::stable_sort (bound.clips, {}, &Graph_Binding::Clip::at);

            return bound;
        }

    }

    std::shared_ptr< const Graph_Binding > bind_graph (std::shared_ptr< const Animation_Graph > graph, std::shared_ptr< const Model > model)
    {
        auto binding = std::make_shared< Graph_Binding >();

        binding->graph   = graph;
        binding->model   = model;
        binding->version = graph->version;

        for (const Graph::Layer & layer : graph->layers)
        {
            Graph_Binding::Layer & bound = binding->layers.emplace_back ();

            bound.mask             = mask_of (model->skeleton, layer.bones);
            bound.weight           = layer.weight;
            bound.weight_parameter = index_of (graph->parameters, layer.weight_parameter);
            bound.first            = std::max (index_of (layer.states, layer.first), 0);

            for (const Graph::State & state : layer.states) bound.states.push_back (bind_state (*graph, state, *model));

            // The arrows of any state are looked at first.
            for (const bool any : { true, false })
            {
                for (const Graph::Transition & transition : layer.transitions)
                {
                    if (transition.from.empty () != any) continue;

                    Graph_Binding::Transition one { index_of (layer.states, transition.from), index_of (layer.states, transition.to), transition.fade, transition.after, {} };

                    bool is_good = one.to >= 0 && (any || one.from >= 0);

                    for (const Graph::Condition & condition : transition.conditions)
                    {
                        const int parameter = index_of (graph->parameters, condition.parameter);

                        // Without its parameter it could be taken when it should not: never, then.
                        if (parameter < 0) is_good = false;

                        one.conditions.push_back ({ parameter, condition.test, condition.value });
                    }

                    if (is_good) bound.transitions.push_back (std::move(one));
                }
            }
        }

        const Skeleton & skeleton = model->skeleton;

        for (const std::string & foot : graph->body.feet)
        {
            if (const Graph_Binding::Limb limb = limb_of (skeleton, foot); limb.end >= 0) binding->feet.push_back (limb);
        }

        binding->hips       = common_of (skeleton, binding->feet);
        binding->left_hand  = limb_of (skeleton, graph->body.left_hand);
        binding->right_hand = limb_of (skeleton, graph->body.right_hand);

        for (const std::string & bone : graph->body.look) if (const int node = find_node (skeleton, bone); node >= 0) binding->look.push_back (node);

        return binding;
    }

}
