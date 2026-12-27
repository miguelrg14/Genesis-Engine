// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "System.hpp"

namespace engine
{

    class Physics_System;

    /// Corrects the pose of the characters whose graph names parts of the body: the feet rest on
    /// what is under them, the head turns to Animator::look_at and the hands reach their targets.
    class Ik_System final : public System
    {
        Physics_System & physics;

    public:

        Ik_System (Registry & registry, Physics_System & physics);

        void execute (float delta_time) override;
    };

}
