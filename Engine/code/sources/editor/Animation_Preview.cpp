// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Animation_Preview.hpp"

#include "Widgets.hpp"
#include "animation/Skeleton.hpp"
#include "resources/Resource_Manager.hpp"
#include "systems/Render_System.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

    void Animation_Preview::draw (Editor_Services & services, const Figure & figure, const glm::vec2 & size)
    {
        const ImVec2 corner = ImGui::GetCursorScreenPos ();
        const ImVec2 wanted (std::floor (std::max (size.x, 16.f)), std::floor (std::max (size.y, 16.f)));
        const ImVec2 end (corner.x + wanted.x, corner.y + wanted.y);

        ImGui::InvisibleButton ("preview", wanted);

        const ImGuiIO & io      = ImGui::GetIO ();
        const bool      hovered = ImGui::IsItemHovered ();

        if (hovered) ImGui::SetItemKeyOwner (ImGuiKey_MouseWheelY);             // the window does not scroll
        if (hovered && io.MouseWheel != 0.f) zoom = std::clamp (zoom * std::pow (0.9f, io.MouseWheel), 0.5f, 2.5f);

        if (hovered && ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left)) { yaw = 70.f; pitch = 8.f; zoom = 1.f; }
        else if (ImGui::IsItemActive () && ImGui::IsMouseDragging (ImGuiMouseButton_Left, 0.f))
        {
            yaw  -= io.MouseDelta.x * 0.5f;
            pitch = std::clamp (pitch + io.MouseDelta.y * 0.5f, -10.f, 80.f);
        }

        if (!ImGui::IsItemVisible () || !figure.model || !figure.mesh || !figure.material || !figure.pose) return;

        // Sixteen texels of shadow map: there are no shadows here.
        if (!renderer) renderer = std::make_unique< Renderer >(16, false);

        if (!floor_mesh)
        {
            floor_mesh               = Mesh::create_cylinder ();
            floor_material           = std::make_shared< Material >();
            floor_material->shader   = services.resources.shader ("lit");
        }

        floor_material->color = glm::mix (ui::theme ().raised, ui::theme ().dim, 0.5f);     // neutral: a dim tint is mud

        target.resize (int(wanted.x), int(wanted.y));

        // The box of a mesh with a skeleton has room for its movements: the character is smaller than it.
        const Bounds    bounds = figure.mesh->get_bounds ();
        const glm::vec3 extent = bounds.get_size ();
        const float     widest = std::max ({ extent.x, extent.y, extent.z, 1e-4f });
        const float     height = extent.y / widest;

        const glm::mat4 model = glm::translate
        (
            glm::scale (glm::mat4(1.f), glm::vec3(1.f / widest)),
            glm::vec3(-bounds.get_center ().x, 0.f, -bounds.get_center ().z)
        );

        const float     aspect = wanted.x / wanted.y;
        const float     y      = glm::radians (yaw), p = glm::radians (pitch);
        const glm::vec3 middle { 0.f, height * 0.34f, 0.f };
        const glm::vec3 eye    = middle + glm::vec3(std::cos (p) * std::sin (y), std::sin (p), std::cos (p) * std::cos (y)) * (1.55f * zoom / std::min (aspect, 1.f));

        Renderer::Frame frame;

        frame.view       = glm::lookAt (eye, middle, glm::vec3(0.f, 1.f, 0.f));
        frame.projection = glm::perspective (glm::radians (30.f), aspect, 0.05f, 50.f);
        frame.width      = int(wanted.x);
        frame.height     = int(wanted.y);
        frame.output     = target.get_buffer ();

        frame.clear_color                    = ui::tone (ui::theme ().get (Tint::violet), ui::theme ().raised, 0.22f);
        frame.lighting.sun                   = { glm::normalize (glm::vec3(-0.5f, -0.8f, -0.4f)), glm::vec3(1.f, 0.96f, 0.9f), 3.f };
        // A studio tinted by the theme around the character, instead of a sky. Its light is the same in
        // a dark theme and in a pale one, where the colours of the panels would burn the character.
        frame.lighting.environment.physical_sky   = false;
        frame.lighting.environment.sky_color      = ui::theme ().get (Tint::violet) * 0.12f + glm::vec3(0.16f);
        frame.lighting.environment.ground_color   = glm::vec3(0.10f);
        frame.lighting.environment.sky_brightness = 1.f;
        frame.lighting.environment.ambient        = 3.f;
        frame.lighting.environment.shadows        = false;
        frame.lighting.environment.occlusion = false;
        frame.lighting.fog.enabled           = false;

        std::vector< glm::mat4 > nodes, bones;

        compute_nodes      (figure.model->skeleton, *figure.pose, nodes);
        compute_bones_from (figure.model->skeleton, nodes, bones);

        renderer->begin_frame (frame);
        renderer->submit      (*figure.mesh, *figure.material, model, bones);
        renderer->submit      (*floor_mesh, *floor_material, glm::scale (glm::translate (glm::mat4(1.f), { 0.f, -0.012f, 0.f }), { 1.1f, 0.02f, 1.1f }));
        renderer->flush       ();
        renderer->end_frame   ();

        ImDrawList & list  = *ImGui::GetWindowDrawList ();
        const float  round = ImGui::GetStyle ().ChildRounding;

        // The first row of an OpenGL texture is the one at the bottom.
        list.AddImageRounded (ImTextureRef(ImTextureID(target.get_texture ())), corner, end, { 0.f, 1.f }, { 1.f, 0.f }, IM_COL32_WHITE, round);

        if (figure.bones_shown)
        {
            const glm::mat4 to_clip = frame.projection * frame.view * model;

            const auto on_screen = [&] (std::size_t node)
            {
                const glm::vec4 point = to_clip * nodes[node][3];
                const float     w     = std::max (point.w, 1e-4f);

                return ImVec2 (corner.x + (point.x / w * 0.5f + 0.5f) * wanted.x, corner.y + (0.5f - point.y / w * 0.5f) * wanted.y);
            };

            list.PushClipRect (corner, end, true);

            const Skeleton & skeleton = figure.model->skeleton;

            for (std::size_t i = 0; i < nodes.size (); ++i)
            {
                const int parent = skeleton.parents[i];

                // A root that is far from the mesh would draw a line to nowhere.
                if (parent < 0 || skeleton.parents[std::size_t(parent)] < 0) continue;

                const bool  is_marked = i < figure.marked.size () && figure.marked[i] > 0.f;
                const ImU32 color     = is_marked ? ui::color (Tint::yellow) : ui::color (ui::theme ().text, 0.7f);

                list.AddLine         (on_screen (std::size_t(parent)), on_screen (i), color, ui::px (is_marked ? 2.5f : 1.5f));
                list.AddCircleFilled (on_screen (i), ui::px (is_marked ? 3.f : 2.f), color);
            }

            list.PopClipRect ();
        }

        list.AddRect (corner, end, ui::color (ui::theme ().accent, hovered ? 0.9f : 0.35f), round, ui::px (hovered ? 2.f : 1.f));
    }

}
