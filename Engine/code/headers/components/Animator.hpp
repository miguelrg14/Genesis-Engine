// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "animation/Animation_Player.hpp"
#include "animation/Model.hpp"
#include "ecs/Entity.hpp"

#include <memory>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace engine
{

    /// What Ik_System remembers from one frame to the next, to change little by little.
    struct Ik_State
    {
        std::vector< float > feet;                          // how far each one is moved up

        glm::vec3 look_point  { 0.f }, left_point { 0.f }, right_point { 0.f };      // in the world
        float     look = 0.f, left = 0.f, right = 0.f;      // how much each one is followed
        float     waited = 0.f;                             // seconds since the last pose
    };

    /// Moves the skeleton of the entity's mesh. The Mesh_Renderer has to use the mesh of the
    /// same model. With a `graph`, its parameters choose what plays:
    /// animator.player.set (*animator.graph, "speed", 3.f). Without one it plays `clip`: change it
    /// at any moment and Animation_System fades from the old one.
    struct Animator
    {
        std::shared_ptr< Model >           model;
        std::shared_ptr< Animation_Graph > graph;           // null or without layers: plays `clip`

        std::string clip;
        float       speed        = 1.f;
        float       fade_seconds = 0.25f;

        // Inverse kinematics, for the parts that the graph names in its body.

        Entity look_at    = null_entity;
        Entity left_hand  = null_entity;                    // what each hand reaches for
        Entity right_hand = null_entity;
        float  ik_weight  = 1.f;                            // of everything, the feet too

        // Written by Animation_System.

        const Animation_Clip * playing       = nullptr;
        const Animation_Clip * previous      = nullptr;
        float                  time          = 0.f;
        float                  previous_time = 0.f;
        float                  fade          = 1.f;         // 1: the new clip only

        Animation_Player                       player;
        std::shared_ptr< const Graph_Binding > binding;
        std::vector< Animation_Player::Told >  told;        // events of this frame

        std::vector< glm::mat4 > bones;                     // empty until the first update
        Pose                     pose;                      // the one of the bones, without inverse kinematics
        bool                     has_new_pose = false;
        float                    screen_size  = 1.f;        // part of the height of the view; 0: far and not seen
        Ik_State                 ik;
    };

}
