// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "System.hpp"

#include <memory>
#include <vector>

namespace engine
{

    class  Event_Bus;
    struct Animator;
    struct Graph_Binding;

    /// Advances every Animator and leaves in it the matrices of its bones. The vertices are
    /// moved by the GPU, when the Renderer draws them.
    class Animation_System final : public System
    {
        Event_Bus & events;

        std::vector< std::shared_ptr< const Graph_Binding > > bindings;     // one per graph and model in use

        unsigned frame    = 0;
        bool     skipping = true;

    public:

        Animation_System (Registry & registry, Event_Bus & events);

        void execute  (float delta_time) override;
        void complete () override;

        /// Each how many frames a character is posed, by the part of the height of the view that
        /// it takes (Animator::screen_size); 0: never.
        static int pose_period (float screen_size);

        /// Off, every character is posed in every frame: to compare.
        void set_skipping (bool value) { skipping = value; }

        /// One Animator. It only touches that component, so several can be updated at once.
        /// A graph is only followed once it has been bound, which execute () does.
        /// Without `poses` time passes, with its events, and the bones stay as they were.
        static void update (Animator & animator, float delta_time, bool poses = true);

    private:

        /// In one thread, before the Animators are shared between them.
        void bind (Animator & animator);
    };

}
