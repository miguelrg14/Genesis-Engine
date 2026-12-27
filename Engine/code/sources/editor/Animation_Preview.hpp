// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "animation/Model.hpp"
#include "editor/Workspace.hpp"
#include "renderer/Render_Target.hpp"
#include "renderer/Renderer.hpp"

#include <memory>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace engine
{

    /// A character in the pose of a graph, on a ground that says where its feet are. It has a renderer
    /// of its own, as Material_Preview.
    class Animation_Preview
    {
        std::unique_ptr< Renderer > renderer;               // made the first time it is seen
        Color_Target                target;

        std::shared_ptr< Mesh     > floor_mesh;
        std::shared_ptr< Material > floor_material;

        float yaw = 70.f, pitch = 8.f, zoom = 1.f;

    public:

        /// What is drawn: a pose of a model. With `bones_shown`, its skeleton over the image; the bones
        /// that `marked` has with something above 0, in the colour of the layers.
        struct Figure
        {
            const Model       * model    = nullptr;
            const Mesh        * mesh     = nullptr;
            const Material    * material = nullptr;
            const Pose        * pose     = nullptr;
            std::vector< float > marked;
            bool                 bones_shown = false;
        };

        /// An item of `size` pixels that turns with the mouse.
        void draw (Editor_Services & services, const Figure & figure, const glm::vec2 & size);
    };

}
