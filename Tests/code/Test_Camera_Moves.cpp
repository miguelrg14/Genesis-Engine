// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"
#include <editor/Camera_Moves.hpp>
#include <glm/gtc/matrix_transform.hpp>

using namespace engine;

namespace
{
    bool near (const glm::vec3 & a, const glm::vec3 & b) { return glm::distance (a, b) < 0.001f; }

    glm::mat4 seen_from (const glm::vec3 & position, float yaw, float pitch)
    {
        const glm::mat4 placement = glm::translate (glm::mat4(1.f), position) * glm::mat4_cast (camera_rotation (yaw, pitch));

        return glm::perspective (glm::radians (60.f), 16.f / 9.f, 0.1f, 100.f) * glm::inverse (placement);
    }

    glm::vec2 on_picture (const glm::mat4 & view_projection, const glm::vec3 & point, const glm::vec2 & size)
    {
        const glm::vec4 clip = view_projection * glm::vec4(point, 1.f);

        return (glm::vec2(clip.x, -clip.y) / clip.w * 0.5f + 0.5f) * size;
    }
}

TEST (an_orbit_keeps_the_distance_and_the_place_of_the_pivot)
{
    const glm::vec3 pivot { 1.f, 2.f, -3.f };
    glm::vec3 position { 4.f, 5.f, 6.f };
    float yaw = 20.f, pitch = -10.f;

    const float     distance = glm::distance (position, pivot);
    const glm::vec2 place    = on_picture (seen_from (position, yaw, pitch), pivot, { 1600.f, 900.f });

    orbit_camera (position, yaw, pitch, pivot, 75.f, -30.f);

    CHECK (std::abs (glm::distance (position, pivot) - distance) < 0.001f);
    CHECK (glm::distance (on_picture (seen_from (position, yaw, pitch), pivot, { 1600.f, 900.f }), place) < 0.1f);
}

TEST (an_orbit_never_turns_over_at_the_poles)
{
    glm::vec3 position { 0.f, 0.f, 5.f };
    float yaw = 0.f, pitch = 0.f;

    for (int i = 0; i < 100; ++i) orbit_camera (position, yaw, pitch, glm::vec3(0.f), 0.f, -10.f);

    CHECK (pitch == -89.f);
    CHECK ((camera_rotation (yaw, pitch) * glm::vec3(0.f, 1.f, 0.f)).y > 0.f);
    CHECK (std::abs (glm::length (position) - 5.f) < 0.001f);
}

TEST (a_pan_keeps_the_point_under_the_mouse)
{
    const glm::vec3 position { 2.f, 3.f, 8.f };
    const float     yaw = 30.f, pitch = -15.f, depth = 6.f;
    const glm::vec2 size { 1600.f, 900.f }, moved { 120.f, -45.f };

    const glm::vec3 point = position + camera_rotation (yaw, pitch) * glm::vec3(0.7f, -0.4f, -depth);
    const glm::vec2 before = on_picture (seen_from (position, yaw, pitch), point, size);

    const float     scale = glm::perspective (glm::radians (60.f), 16.f / 9.f, 0.1f, 100.f)[1][1];
    const glm::vec3 there = pan_camera (position, yaw, pitch, moved, depth, scale, size.y);

    CHECK (glm::distance (on_picture (seen_from (there, yaw, pitch), point, size), before + moved) < 0.1f);
}

TEST (a_zoom_never_goes_through_the_pivot)
{
    const glm::vec3 pivot { 0.f, 1.f, 0.f };
    glm::vec3 position { 0.f, 1.f, 10.f };

    const float first = 10.f - dolly_camera (position, pivot, 0.8f).z;

    for (int i = 0; i < 200; ++i) position = dolly_camera (position, pivot, 0.8f);

    CHECK (position.z > 0.2f && position.z < 0.3f);
    CHECK (first > position.z - dolly_camera (position, pivot, 0.8f).z);       // slower when near
    CHECK (near (dolly_camera ({ 0.f, 1.f, 0.1f }, pivot, 0.8f), { 0.f, 1.f, 0.1f }));
    CHECK (near (dolly_camera (pivot, pivot, 0.8f), pivot));
}

TEST (the_pivot_is_the_selection_only_when_it_is_seen)
{
    const glm::mat4 view_projection = seen_from ({ 0.f, 0.f, 5.f }, 0.f, 0.f);
    const glm::vec3 otherwise { 9.f, 9.f, 9.f };

    CHECK (near (choose_pivot (glm::vec3(1.f, 0.f, 0.f),  otherwise, view_projection), { 1.f, 0.f, 0.f }));
    CHECK (near (choose_pivot (glm::vec3(0.f, 0.f, 20.f), otherwise, view_projection), otherwise));      // behind
    CHECK (near (choose_pivot (glm::vec3(50.f, 0.f, 0.f), otherwise, view_projection), otherwise));      // to a side
    CHECK (near (choose_pivot (std::nullopt,              otherwise, view_projection), otherwise));
}
