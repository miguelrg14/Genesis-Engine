// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Camera_Moves.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

    glm::quat camera_rotation (float yaw, float pitch)
    {
        return glm::angleAxis (glm::radians (yaw), glm::vec3(0.f, 1.f, 0.f)) * glm::angleAxis (glm::radians (pitch), glm::vec3(1.f, 0.f, 0.f));
    }

    void orbit_camera (glm::vec3 & position, float & yaw, float & pitch, const glm::vec3 & pivot, float turn_yaw, float turn_pitch)
    {
        // Where the camera is as seen by itself, which the turn does not change.
        const glm::vec3 offset = glm::inverse (camera_rotation (yaw, pitch)) * (position - pivot);

        yaw     += turn_yaw;
        pitch    = std::clamp (pitch + turn_pitch, -89.f, 89.f);
        position = pivot + camera_rotation (yaw, pitch) * offset;
    }

    glm::vec3 pan_camera (const glm::vec3 & position, float yaw, float pitch, const glm::vec2 & moved, float depth, float vertical_scale, float view_height)
    {
        const float per_pixel = 2.f * std::max (depth, 0.1f) / (vertical_scale * std::max (view_height, 1.f));

        return position + camera_rotation (yaw, pitch) * glm::vec3(-moved.x, moved.y, 0.f) * per_pixel;
    }

    glm::vec3 dolly_camera (const glm::vec3 & position, const glm::vec3 & pivot, float factor)
    {
        const glm::vec3 offset   = position - pivot;
        const float     distance = glm::length (offset);

        if (distance < 1e-5f) return position;

        // Already closer than the nearest: it does not jump back.
        const float wanted = std::clamp (distance * factor, std::min (distance, 0.25f), std::max (distance, 5000.f));

        return pivot + offset * (wanted / distance);
    }

    glm::vec3 choose_pivot (const std::optional< glm::vec3 > & selection, const glm::vec3 & otherwise, const glm::mat4 & view_projection)
    {
        if (!selection) return otherwise;

        const glm::vec4 clip = view_projection * glm::vec4(*selection, 1.f);

        const bool in_view = clip.w > 0.1f && std::abs (clip.x) <= clip.w && std::abs (clip.y) <= clip.w;

        return in_view ? *selection : otherwise;
    }

}
