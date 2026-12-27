// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <animation/Inverse_Kinematics.hpp>
#include <animation/Skeleton.hpp>
#include <components/Animator.hpp>
#include <components/Box_Collider.hpp>
#include <components/Transform.hpp>
#include <events/Animation_Events.hpp>
#include <events/Event_Bus.hpp>
#include <systems/Animation_System.hpp>
#include <systems/Ik_System.hpp>
#include <systems/Physics_System.hpp>
#include <systems/Transform_System.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

using namespace engine;

namespace
{

    bool near (const glm::vec3 & a, const glm::vec3 & b) { return glm::distance (a, b) < 1e-4f; }

    /// An arm along X: shoulder at the origin and elbow one unit away.
    Skeleton make_arm ()
    {
        Skeleton arm;
        arm.parents      = { -1, 0 };
        arm.rest         = { Joint_Pose{}, Joint_Pose{ glm::vec3(1.f, 0.f, 0.f) } };
        arm.joints       = { 0, 1 };
        arm.inverse_bind = { glm::mat4(1.f), glm::translate (glm::mat4(1.f), glm::vec3(-1.f, 0.f, 0.f)) };
        return arm;
    }

    /// The elbow bends 90 degrees around Z in one second.
    Animation_Clip make_bend (const char * name, float degrees)
    {
        const glm::quat end = glm::angleAxis (glm::radians (degrees), glm::vec3(0.f, 0.f, 1.f));

        return { name, 1.f, { { 1, Animation_Clip::Target::rotation, false, { 0.f, 1.f }, { { 0.f, 0.f, 0.f, 1.f }, { end.x, end.y, end.z, end.w } } } } };
    }

    glm::vec3 hand (const std::vector< glm::mat4 > & bones) { return glm::vec3(bones[1] * glm::vec4(2.f, 0.f, 0.f, 1.f)); }

}

TEST (bones_do_nothing_in_the_rest_pose)
{
    const Skeleton arm = make_arm ();
    std::vector< glm::mat4 > bones;

    compute_bones (arm, arm.rest, bones);

    CHECK (near (hand (bones), { 2.f, 0.f, 0.f }));
}

TEST (bones_follow_the_animation_and_the_parent)
{
    const Skeleton arm = make_arm ();
    Pose pose = arm.rest;
    std::vector< glm::mat4 > bones;

    sample (make_bend ("bend", 90.f), 1.f, pose);
    compute_bones (arm, pose, bones);
    CHECK (near (hand (bones), { 1.f, 1.f, 0.f }));

    // The shoulder turns too: it takes the forearm with it.
    pose[0].rotation = glm::angleAxis (glm::radians (90.f), glm::vec3(0.f, 0.f, 1.f));
    compute_bones (arm, pose, bones);
    CHECK (near (hand (bones), { -1.f, 1.f, 0.f }));
}

TEST (sample_interpolates_and_holds_the_ends)
{
    const Animation_Clip slide { "slide", 2.f, { { 0, Animation_Clip::Target::position, false, { 1.f, 2.f }, { glm::vec4(0.f), glm::vec4(4.f, 0.f, 0.f, 0.f) } } } };
    Pose pose (1);

    sample (slide, 0.0f, pose); CHECK (std::abs (pose[0].position.x)       < 1e-5f);
    sample (slide, 1.5f, pose); CHECK (std::abs (pose[0].position.x - 2.f) < 1e-5f);
    sample (slide, 9.0f, pose); CHECK (std::abs (pose[0].position.x - 4.f) < 1e-5f);

    Animation_Clip jump = slide;
    jump.tracks[0].step = true;
    sample (jump, 1.9f, pose); CHECK (std::abs (pose[0].position.x) < 1e-5f);
}

TEST (animator_fades_between_clips_and_repeats)
{
    Animator animator;
    animator.model           = std::make_shared< Model >();
    animator.model->skeleton = make_arm ();
    animator.model->clips    = { make_bend ("up", 90.f), make_bend ("down", -90.f) };
    animator.clip            = "up";
    animator.fade_seconds    = 0.5f;

    Animation_System::update (animator, 0.75f);
    CHECK (animator.fade == 1.f);                       // nothing to fade from
    CHECK (hand (animator.bones).y > 0.5f);

    Animation_System::update (animator, 0.5f);
    CHECK (std::abs (animator.time - 0.25f) < 1e-4f);   // 1.25 seconds of a clip of one

    animator.clip = "down";
    Animation_System::update (animator, 0.25f);
    CHECK (std::abs (animator.fade - 0.5f) < 1e-4f);

    Animation_System::update (animator, 0.5f);
    CHECK (animator.fade == 1.f);
    CHECK (hand (animator.bones).y < -0.5f);
}

namespace
{

    /// A leg that hangs, with the knee a little forward: hip at 2, knee at 1, foot on the ground.
    Skeleton make_leg ()
    {
        Skeleton leg;
        leg.parents = { -1, 0, 1 };
        leg.rest    = { Joint_Pose{ { 0.f, 2.f, 0.f } }, Joint_Pose{ { 0.f, -0.9f, 0.3f } }, Joint_Pose{ { 0.f, -0.9f, -0.3f } } };
        return leg;
    }

    glm::vec3 at (const std::vector< glm::mat4 > & nodes, int node) { return glm::vec3(nodes[std::size_t(node)][3]); }

    struct Leg
    {
        Skeleton                 skeleton = make_leg ();
        Pose                     pose     = skeleton.rest;
        std::vector< glm::mat4 > nodes;

        Leg () { compute_nodes (skeleton, pose, nodes); }

        void reach (const glm::vec3 & target, float weight = 1.f) { solve_limb (skeleton, pose, nodes, 0, 1, 2, target, weight); }

        float length (int node) const { return glm::distance (at (nodes, node), at (nodes, node - 1)); }
    };

    bool close_to (const glm::vec3 & a, const glm::vec3 & b) { return glm::distance (a, b) < 0.01f; }

}

TEST (a_limb_reaches_its_target)
{
    Leg leg;
    leg.reach ({ 0.4f, 0.6f, 0.2f });

    CHECK (close_to (at (leg.nodes, 2), { 0.4f, 0.6f, 0.2f }));
    CHECK (close_to (at (leg.nodes, 0), { 0.f, 2.f, 0.f }));
}

TEST (a_limb_too_short_stretches_without_breaking)
{
    Leg leg;
    leg.reach ({ 10.f, 2.f, 0.f });

    const glm::vec3 foot = at (leg.nodes, 2);

    CHECK (foot.x > 1.8f && std::abs (foot.y - 2.f) < 0.05f && std::isfinite (foot.z));

    leg.reach ({ 0.f, 2.f, 0.f });                  // at its own start
    CHECK (std::isfinite (at (leg.nodes, 2).x));
}

TEST (a_limb_keeps_the_way_it_bends)
{
    Leg leg;
    leg.reach ({ 0.f, 0.8f, 0.f });

    CHECK (at (leg.nodes, 1).z > 0.3f);             // the knee still goes forward
}

TEST (weight_zero_changes_nothing)
{
    Leg leg;
    leg.reach ({ 1.f, 1.f, 1.f }, 0.f);
    solve_look (leg.skeleton, leg.pose, leg.nodes, { 1, 2 }, { 5.f, 0.f, 0.f }, 0.f);

    for (std::size_t i = 0; i < leg.pose.size (); ++i) CHECK (leg.pose[i].rotation == leg.skeleton.rest[i].rotation);
}

TEST (a_look_stops_at_its_limit)
{
    Skeleton neck;
    neck.parents = { -1, 0 };
    neck.rest    = { Joint_Pose{}, Joint_Pose{ { 0.f, 1.f, 0.f } } };

    const auto turned = [&] (const glm::vec3 & target)
    {
        Pose pose = neck.rest;
        std::vector< glm::mat4 > nodes;
        compute_nodes (neck, pose, nodes);
        solve_look (neck, pose, nodes, { 0, 1 }, target, 1.f, 60.f);

        const glm::vec3 front = glm::normalize (glm::vec3(nodes[1] * glm::vec4(0.f, 0.f, 1.f, 0.f)));
        return glm::degrees (std::acos (glm::clamp (front.z, -1.f, 1.f)));
    };

    CHECK (std::abs (turned ({ 5.f, 1.f, 5.f }) - 45.f) < 2.f);       // within reach
    CHECK (std::abs (turned ({ 9.f, 1.f, 1.f }) - 60.f) < 2.f);       // to the side: the limit
    CHECK (turned ({ 0.1f, 1.f, -9.f }) < 1.f);                       // behind: it does not try
}

TEST (ik_keeps_the_length_of_the_bones)
{
    Leg leg;
    const float upper = leg.length (1), lower = leg.length (2);

    for (const glm::vec3 & target : { glm::vec3(1.f, 0.5f, 0.f), glm::vec3(-0.5f, 1.5f, -1.f), glm::vec3(0.f, -5.f, 0.f) })
    {
        leg.reach (target);
        CHECK (std::abs (leg.length (1) - upper) < 1e-3f && std::abs (leg.length (2) - lower) < 1e-3f);
    }
}

namespace
{

    constexpr float ik_frame = 1.f / 60.f;

    /// One character with two legs, standing at the origin, and the systems that move it.
    struct Ik_World
    {
        Registry         registry;
        Event_Bus        events;
        Transform_System transforms { registry };
        Physics_System   physics    { registry, events, transforms };
        Animation_System animations { registry, events };
        Ik_System        ik         { registry, physics };

        std::shared_ptr< Animation_Graph > graph = std::make_shared< Animation_Graph >();
        Entity                             character = null_entity;

        Ik_World ()
        {
            auto model = std::make_shared< Model >();
            Skeleton & legs = model->skeleton;

            legs.parents      = { -1, 0, 1, 2, 0, 4, 5 };
            legs.names        = { "hips", "thigh L", "shin L", "foot L", "thigh R", "shin R", "foot R" };
            legs.rest         = { Joint_Pose{ { 0.f, 1.f, 0.f } },
                                  Joint_Pose{ { -0.5f, 0.f, 0.f } }, Joint_Pose{ { 0.f, -0.5f, 0.1f } }, Joint_Pose{ { 0.f, -0.5f, -0.1f } },
                                  Joint_Pose{ {  0.5f, 0.f, 0.f } }, Joint_Pose{ { 0.f, -0.5f, 0.1f } }, Joint_Pose{ { 0.f, -0.5f, -0.1f } } };
            legs.joints       = { 3, 6 };
            legs.inverse_bind = { glm::mat4(1.f), glm::mat4(1.f) };

            graph->layers.resize (1);
            graph->layers[0].states.push_back ({ .name = "Nothing" });
            graph->body.feet = { "foot L", "foot R" };

            character = registry.create ();
            registry.add< Transform >(character);
            Animator & animator = registry.add< Animator >(character);
            animator.model = model;
            animator.graph = graph;
        }

        Entity box (const glm::vec3 & position, const glm::vec3 & half)
        {
            const Entity entity = registry.create ();
            registry.add< Transform    >(entity).position = position;
            registry.add< Box_Collider >(entity, half, glm::vec3(0.f), false, true);
            return entity;
        }

        void run (int frames = 120)
        {
            for (int i = 0; i < frames; ++i)
            {
                animations.execute (ik_frame);
                transforms.update  ();
                physics   .execute (ik_frame);
                ik        .execute (ik_frame);
            }
        }

        /// Where the foot ends up: its bone has no offset of its own.
        glm::vec3 foot (int which) { return glm::vec3(registry.get< Animator >(character).bones[std::size_t(which)][3]); }
    };

}

TEST (feet_find_the_step_under_them)
{
    Ik_World world;

    world.box ({  0.5f, -0.3f, 0.f }, { 0.3f, 0.5f, 1.f });         // under the right foot, 0.2 up
    world.box ({ -0.5f, -0.7f, 0.f }, { 0.3f, 0.5f, 1.f });         // under the left one, 0.2 down
    world.run ();

    CHECK (std::abs (world.foot (0).y + 0.2f) < 0.02f);
    CHECK (std::abs (world.foot (1).y - 0.2f) < 0.02f);
}

TEST (an_animal_leans_with_the_ground)
{
    Ik_World world;
    Skeleton & legs = const_cast< Model & >(*world.registry.get< Animator >(world.character).model).skeleton;

    legs.rest[1].position.z =  0.5f;                                // the left leg in front,
    legs.rest[4].position.z = -0.5f;                                // the right one behind

    world.box ({ -0.5f, -0.3f,  0.5f }, { 0.3f, 0.5f, 0.3f });      // 0.2 up in front
    world.run ();

    const Animator & animator = world.registry.get< Animator >(world.character);

    CHECK (std::abs (world.foot (0).y - 0.2f) < 0.02f && std::abs (world.foot (1).y) < 0.02f);
    CHECK (animator.pose[0].rotation == legs.rest[0].rotation);     // the animation itself is not touched
}

TEST (feet_ignore_their_own_collider)
{
    Ik_World world;

    // The collider of a character covers its feet: the object above holds it.
    const Entity body = world.box ({ 0.f, 0.f, 0.f }, { 1.f, 0.3f, 1.f });
    world.registry.get< Transform >(world.character).parent = body;
    world.run ();

    CHECK (std::abs (world.foot (0).y) < 0.02f && std::abs (world.foot (1).y) < 0.02f);
}

TEST (a_target_that_is_gone_is_ignored)
{
    Ik_World world;
    world.graph->body.feet.clear ();
    world.graph->body.left_hand = "foot L";

    const Entity target = world.registry.create ();
    world.registry.add< Transform >(target).position = { -0.5f, 0.5f, 0.3f };
    world.registry.get< Animator >(world.character).left_hand = target;
    world.run ();

    CHECK (glm::distance (world.foot (0), glm::vec3(-0.5f, 0.5f, 0.3f)) < 0.03f);

    world.registry.destroy (target);
    world.run ();

    CHECK (glm::distance (world.foot (0), glm::vec3(-0.5f, 0.f, 0.f)) < 0.03f);
}

TEST (far_characters_are_posed_less_often)
{
    CHECK (Animation_System::pose_period (0.5f)   == 1);
    CHECK (Animation_System::pose_period (0.08f)  == 2);
    CHECK (Animation_System::pose_period (0.001f) == 4);        // hidden, but its shadow is near
    CHECK (Animation_System::pose_period (0.f)    == 0);

    Ik_World world;
    Animator & animator = world.registry.get< Animator >(world.character);

    world.animations.execute (ik_frame);
    animator.screen_size = 0.01f;

    int posed = 0;

    for (int i = 0; i < 40; ++i)
    {
        animator.has_new_pose = false;
        world.animations.execute (ik_frame);
        posed += animator.has_new_pose;
    }

    CHECK (posed == 10);
}

TEST (a_hidden_character_still_tells_its_events)
{
    Ik_World world;
    Animator & animator = world.registry.get< Animator >(world.character);

    const_cast< Model & >(*animator.model).clips.push_back ({ "walk", 0.5f, {} });
    world.graph->layers[0].states[0].clips.push_back ({ "walk" });
    world.graph->events.push_back ({ "walk", 0.5f, "step" });

    int steps = 0;
    world.events.subscribe< Animation_Event >([&] (const Animation_Event & ) { ++steps; });

    const auto run_one_second = [&]
    {
        for (int i = 0; i < 60; ++i) { world.animations.execute (ik_frame); world.animations.complete (); world.events.dispatch (); }
    };

    animator.screen_size = 0.f;
    run_one_second ();

    CHECK (steps == 2);
}

TEST (a_character_always_gets_its_first_pose)
{
    Ik_World world;
    Animator & animator = world.registry.get< Animator >(world.character);

    animator.screen_size = 0.f;
    world.animations.execute (ik_frame);

    CHECK (animator.bones.size () == 2 && animator.has_new_pose);

    animator.has_new_pose = false;
    world.animations.execute (ik_frame);

    CHECK (!animator.has_new_pose);
}
