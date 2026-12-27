// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace engine
{

    // How the camera of the editor moves around what is being looked at. Angles are in degrees.

    glm::quat camera_rotation (float yaw, float pitch);

    /// Turns around the pivot: it stays as far and at the same place of the picture. The pitch stops
    /// short of the poles, so the picture never turns over.
    void orbit_camera (glm::vec3 & position, float & yaw, float & pitch, const glm::vec3 & pivot, float turn_yaw, float turn_pitch);

    /// Where the camera goes so that a point at that depth follows the mouse. `moved` is in pixels,
    /// downwards positive, and `vertical_scale` is the [1][1] of the projection.
    glm::vec3 pan_camera (const glm::vec3 & position, float yaw, float pitch, const glm::vec2 & moved, float depth, float vertical_scale, float view_height);

    /// Closer (factor under 1) or farther along the line to the pivot: each step is a part of the
    /// distance, and the pivot is never gone through.
    glm::vec3 dolly_camera (const glm::vec3 & position, const glm::vec3 & pivot, float factor);

    /// The centre of the selection if it is in the picture, and else the other point.
    glm::vec3 choose_pivot (const std::optional< glm::vec3 > & selection, const glm::vec3 & otherwise, const glm::mat4 & view_projection);

}
