// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "systems/Ik_System.hpp"

#include "../animation/Graph_Binding.hpp"
#include "animation/Inverse_Kinematics.hpp"
#include "components/Animator.hpp"
#include "components/Transform.hpp"
#include "systems/Physics_System.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace engine
{

    namespace
    {

        constexpr float foot_reach  = 0.4f;                 // how much higher or lower the ground can be
        constexpr float foot_speed  = 12.f;                 // how fast each thing gets to where it has to be
        constexpr float other_speed = 6.f;

        /// The part of the way that is done in this time, the same at any frame rate.
        float part_of (float speed, float seconds) { return 1.f - std::exp (-speed * seconds); }

        glm::vec3 to_space (const glm::mat4 & matrix, const glm::vec3 & point) { return glm::vec3(matrix * glm::vec4(point, 1.f)); }

        /// Takes the body to where its legs can reach their feet. With legs in front and behind,
        /// as an animal, it first leans with the ground; then it goes down for the lowest foot.
        void move_body (const Graph_Binding & binding, const Skeleton & skeleton, const glm::mat4 & world, float middle,
                        const std::vector< float > & raised, Pose & pose, std::vector< glm::mat4 > & nodes)
        {
            constexpr float most_lean = 0.6f;               // radians

            const auto root_of = [&] (std::size_t i) { return to_space (world, glm::vec3(nodes[std::size_t(binding.feet[i].start)][3])); };

            glm::vec3 front { 0.f }, back { 0.f };          // where the legs of each end start, in the world
            float     front_raised = 0.f, back_raised = 0.f;
            int       fronts = 0, backs = 0;

            std::vector< float > heights;

            for (std::size_t i = 0; i < binding.feet.size (); ++i)
            {
                const bool      ahead = glm::vec3(nodes[std::size_t(binding.feet[i].end)][3]).z > middle;
                const glm::vec3 root  = root_of (i);

                (ahead ? front        : back       ) += root;
                (ahead ? front_raised : back_raised) += raised[i];
                ++(ahead ? fronts : backs);

                heights.push_back (root.y);
            }

            float move = 0.f;

            if (fronts > 0 && backs > 0)
            {
                front /= float(fronts);  front_raised /= float(fronts);
                back  /= float(backs);   back_raised  /= float(backs);

                const float length = glm::length (glm::vec2(front.x - back.x, front.z - back.z));

                if (length > 0.05f)
                {
                    const float lean = glm::clamp (std::atan ((front_raised - back_raised) / length), -most_lean, most_lean);

                    // The front of the model is +Z: turning back around X lifts it.
                    turn_node (skeleton, pose, nodes, binding.hips, glm::angleAxis (-lean, glm::vec3(1.f, 0.f, 0.f)));

                    move = (front_raised + back_raised) * 0.5f;
                }
            }

            float drop = 0.f;

            for (std::size_t i = 0; i < binding.feet.size (); ++i) drop = std::min (drop, raised[i] - move - (root_of (i).y - heights[i]));

            const int       above = skeleton.parents[std::size_t(binding.hips)];
            const glm::mat4 frame = above >= 0 ? world * nodes[std::size_t(above)] : world;

            pose[std::size_t(binding.hips)].position += glm::inverse (glm::mat3(frame)) * glm::vec3(0.f, move + drop, 0.f);
            compute_nodes_from (skeleton, pose, binding.hips, nodes);
        }

        /// Goes towards the target entity, or lets it go if there is none.
        void follow (const Registry & registry, Entity target, float & amount, glm::vec3 & point, float seconds)
        {
            const Transform * transform = registry.valid (target) ? registry.try_get< Transform >(target) : nullptr;
            const float       part      = part_of (other_speed, seconds);

            if (transform)
            {
                const glm::vec3 wanted = transform->get_world_position ();

                // From nothing it starts at the target: only the amount grows.
                point = amount > 0.f ? glm::mix (point, wanted, part) : wanted;
            }

            amount = glm::mix (amount, transform ? 1.f : 0.f, part);

            if (amount < 0.001f) amount = 0.f;
        }

    }

    Ik_System::Ik_System (Registry & given_registry, Physics_System & given_physics)
    :
        System ("Ik_System", Priority::ik, given_registry),
        physics(given_physics)
    {
        set_simulation (true);
    }

    void Ik_System::execute (float delta_time)
    {
        registry.view< Transform, Animator >().each ([this, delta_time] (Entity entity, const Transform & transform, Animator & animator)
        {
            const Graph_Binding * binding = animator.binding.get ();

            if (!binding || !animator.model) return;

            Ik_State & ik = animator.ik;

            ik.waited += delta_time;

            if (!animator.has_new_pose || animator.pose.size () != animator.model->skeleton.parents.size ()) return;

            animator.has_new_pose = false;

            const float seconds = ik.waited;
            ik.waited = 0.f;

            // Too small on the screen to be worth it: it fades out instead of switching off.
            const float weight = glm::clamp (animator.ik_weight, 0.f, 1.f) * glm::clamp ((animator.screen_size - 0.04f) / 0.02f, 0.f, 1.f);

            follow (registry, animator.look_at,    ik.look,  ik.look_point,  seconds);
            follow (registry, animator.left_hand,  ik.left,  ik.left_point,  seconds);
            follow (registry, animator.right_hand, ik.right, ik.right_point, seconds);

            const bool looks  = ik.look  > 0.f && !binding->look.empty ();
            const bool lefts  = ik.left  > 0.f && binding->left_hand .end >= 0;
            const bool rights = ik.right > 0.f && binding->right_hand.end >= 0;

            if (weight <= 0.f || (binding->feet.empty () && !looks && !lefts && !rights)) { ik.feet.clear (); return; }

            const Skeleton & skeleton = animator.model->skeleton;
            const glm::mat4  to_model = glm::inverse (transform.world);

            thread_local Pose                     pose;          // kept to reuse their memory
            thread_local std::vector< glm::mat4 > nodes;

            pose = animator.pose;
            compute_nodes (skeleton, pose, nodes);

            if (!binding->feet.empty ())
            {
                Entity root = entity;
                for (const Transform * above = &transform; registry.valid (above->parent) && registry.has< Transform >(above->parent); above = &registry.get< Transform >(root)) root = above->parent;

                const float base = transform.world[3].y;

                ik.feet.resize (binding->feet.size (), 0.f);

                std::vector< glm::vec3 > goals;
                std::vector< float >     raised;
                float                    middle = 0.f;      // of the feet, along the front of the model

                for (std::size_t i = 0; i < binding->feet.size (); ++i)
                {
                    const glm::vec3 in_model = glm::vec3(nodes[std::size_t(binding->feet[i].end)][3]);
                    const glm::vec3 foot     = to_space (transform.world, in_model);

                    const auto hit = physics.raycast ({ { foot.x, base + foot_reach, foot.z }, { 0.f, -1.f, 0.f } }, foot_reach * 2.f, { .ignored = root, .only_static = true });

                    ik.feet[i] = glm::mix (ik.feet[i], hit ? hit->point.y - base : 0.f, part_of (foot_speed, seconds));
                    middle    += in_model.z / float(binding->feet.size ());

                    // Added to where the animation has it, so the step keeps its swing.
                    raised.push_back (ik.feet[i] * weight);
                    goals .push_back (foot + glm::vec3(0.f, raised.back (), 0.f));
                }

                if (binding->hips >= 0) move_body (*binding, skeleton, transform.world, middle, raised, pose, nodes);

                for (std::size_t i = 0; i < binding->feet.size (); ++i)
                {
                    const Graph_Binding::Limb & leg = binding->feet[i];
                    solve_limb (skeleton, pose, nodes, leg.start, leg.middle, leg.end, to_space (to_model, goals[i]), 1.f);
                }
            }

            // After the feet: a hand that reaches for something leaves the ground.
            const auto reach = [&] (const Graph_Binding::Limb & arm, const glm::vec3 & point, float amount)
            {
                solve_limb (skeleton, pose, nodes, arm.start, arm.middle, arm.end, to_space (to_model, point), amount * weight);
            };

            if (lefts)  reach (binding->left_hand,  ik.left_point,  ik.left);
            if (rights) reach (binding->right_hand, ik.right_point, ik.right);

            if (looks) solve_look (skeleton, pose, nodes, binding->look, to_space (to_model, ik.look_point), ik.look * weight);

            compute_bones_from (skeleton, nodes, animator.bones);
        });
    }

}
