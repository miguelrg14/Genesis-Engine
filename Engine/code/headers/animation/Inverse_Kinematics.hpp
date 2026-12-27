// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Skeleton.hpp"

#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace engine
{

    // Both change a pose that is already made, and keep `nodes` (compute_nodes of it) up to date.
    // Targets are in the space of the model.

    /// Turns a node, and all under it, by a rotation given in the space of the model.
    void turn_node (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, int node, const glm::quat & by);

    /// Bends the limb of three nodes so that `end` reaches the target. Too far: it stretches
    /// towards it. The limb keeps the way it was bent, and its bones keep their length.
    void solve_limb (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, int start, int middle, int end, const glm::vec3 & target, float weight);

    /// Shares between the nodes of a chain, from the body to the head, the turn that takes the
    /// front of the model (+Z) towards the target. It turns `most_degrees` at most, and gives
    /// up little by little with what is well behind.
    void solve_look (const Skeleton & skeleton, Pose & pose, std::vector< glm::mat4 > & nodes, const std::vector< int > & chain, const glm::vec3 & target, float weight, float most_degrees = 70.f);

}
