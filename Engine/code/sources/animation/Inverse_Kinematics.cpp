// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "animation/Inverse_Kinematics.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace engine
{

    namespace
    {

        constexpr float tiny = 1e-6f;

        glm::vec3 position_of (const std::vector< glm::mat4 > & nodes, int node) { return glm::vec3(nodes[std::size_t(node)][3]); }

        /// The shortest turn that takes one direction to another; both of length 1.
        glm::quat between (const glm::vec3 & from, const glm::vec3 & to)
        {
            const float cosine = glm::clamp (glm::dot (from, to), -1.f, 1.f);
            glm::vec3   axis   = glm::cross (from, to);

            if (glm::length (axis) < tiny)
            {
                if (cosine > 0.f) return { 1.f, 0.f, 0.f, 0.f };

                // Opposite: any axis across them.
                axis = glm::cross (from, std::abs (from.x) < 0.9f ? glm::vec3(1.f, 0.f, 0.f) : glm::vec3(0.f, 1.f, 0.f));
            }

            return glm::angleAxis (std::acos (cosine), glm::normalize (axis));
        }

    }

    void turn_node (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, int node, const glm::quat & by)
    {
        const int parent = skeleton.parents[std::size_t(node)];

        glm::quat above (1.f, 0.f, 0.f, 0.f);

        if (parent >= 0)
        {
            const glm::mat3 axes (nodes[std::size_t(parent)]);
            above = glm::quat_cast (glm::mat3(glm::normalize (axes[0]), glm::normalize (axes[1]), glm::normalize (axes[2])));
        }

        Joint_Pose & joint = pose[std::size_t(node)];
        joint.rotation = glm::normalize (glm::inverse (above) * by * above * joint.rotation);

        compute_nodes_from (skeleton, pose, node, nodes);
    }

    void solve_limb (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, int start, int middle, int end, const glm::vec3 & target, float weight)
    {
        if (weight <= 0.f || start < 0 || middle < 0 || end < 0) return;

        const glm::vec3 root  = position_of (nodes, start);
        const glm::vec3 knee  = position_of (nodes, middle);
        const glm::vec3 tip   = position_of (nodes, end);
        const glm::vec3 goal  = glm::mix (tip, target, std::min (weight, 1.f));

        const float upper = glm::length (knee - root);
        const float lower = glm::length (tip - knee);

        if (upper < tiny || lower < tiny || glm::length (goal - root) < tiny) return;

        // First the middle: it sets how far the end is from the start.
        const float longest = (upper + lower) * 0.999f;
        const float reach   = glm::clamp (glm::length (goal - root), std::min (std::abs (upper - lower) * 1.001f, longest), longest);

        const glm::vec3 back = glm::normalize (root - knee);
        const glm::vec3 on   = glm::normalize (tip - knee);

        const float now    = std::acos (glm::clamp (glm::dot (back, on), -1.f, 1.f));
        const float wanted = std::acos (glm::clamp ((upper * upper + lower * lower - reach * reach) / (2.f * upper * lower), -1.f, 1.f));

        glm::vec3 axis = glm::cross (back, on);

        // A straight limb has no way of its own to bend: across the front of the model.
        if (glm::length (axis) < 1e-4f) axis = glm::cross (back, std::abs (back.z) < 0.9f ? glm::vec3(0.f, 0.f, 1.f) : glm::vec3(1.f, 0.f, 0.f));

        turn_node (skeleton, pose, nodes, middle, glm::angleAxis (wanted - now, glm::normalize (axis)));

        // Then the start: it points the whole limb to the goal.
        const glm::vec3 reached = position_of (nodes, end) - root;

        if (glm::length (reached) > tiny) turn_node (skeleton, pose, nodes, start, between (glm::normalize (reached), glm::normalize (goal - root)));
    }

    void solve_look (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, const std::vector< int > & chain, const glm::vec3 & target, float weight, float most_degrees)
    {
        if (weight <= 0.f || chain.empty ()) return;

        const glm::vec3 away = target - position_of (nodes, chain.back ());

        if (glm::length (away) < tiny) return;

        const glm::vec3 front (0.f, 0.f, 1.f);
        const glm::vec3 direction = glm::normalize (away);
        const float     angle     = std::acos (glm::clamp (glm::dot (front, direction), -1.f, 1.f));

        // Right behind, left and right are the same: following it would swing the head from one
        // side to the other.
        const float behind = 1.f - glm::smoothstep (glm::radians (110.f), glm::radians (150.f), angle);

        glm::vec3 axis = glm::cross (front, direction);

        if (behind <= 0.f || glm::length (axis) < tiny) return;

        const float part = std::min (angle, glm::radians (most_degrees)) * std::min (weight, 1.f) * behind / float(chain.size ());

        for (const int node : chain) turn_node (skeleton, pose, nodes, node, glm::angleAxis (part, glm::normalize (axis)));
    }

}
