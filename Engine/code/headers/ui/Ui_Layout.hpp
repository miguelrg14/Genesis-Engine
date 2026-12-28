// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "ecs/Registry.hpp"

#include <cstddef>
#include <functional>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace engine
{

    struct Ui_Canvas;
    struct Ui_Element;
    struct Ui_Text;

    /// In pixels from the top left corner of the screen.
    struct Ui_Rect
    {
        glm::vec2 position { 0.f };
        glm::vec2 size     { 0.f };

        glm::vec2 end      () const { return position + size;        }
        glm::vec2 center   () const { return position + size * 0.5f; }

        bool contains (const glm::vec2 & point) const
        {
            return point.x >= position.x && point.y >= position.y && point.x < position.x + size.x && point.y < position.y + size.y;
        }

        /// Around its center.
        Ui_Rect grown (const glm::vec2 & by) const { return { position - by, size + by * 2.f }; }
    };

    /// Where an element is in this frame.
    struct Ui_Item
    {
        Entity  entity  = null_entity;
        Entity  canvas  = null_entity;
        Ui_Rect rect;
        Ui_Rect parent;
        float   scale   = 1.f;                      // pixels of a unit
        float   opacity = 1.f;
        bool    placed  = false;                    // by a list, or over something of the world
        Ui_Rect clip { glm::vec2(-1e7f), glm::vec2(2e7f) };     // nothing of it is seen outside this

        glm::vec2   scroll     { 0.f };             // of a Ui_Scroll, in units, inside its limits
        glm::vec2   scroll_max { 0.f };
        std::size_t end = 0;                        // the item after the last one that is inside

        /// The point is on a part of the element that is seen.
        bool is_under (const glm::vec2 & point) const { return rect.contains (point) && clip.contains (point); }
    };

    struct Ui_Screen
    {
        std::vector< Ui_Item > items;               // the first ones are under the next ones
        Entity                 menu = null_entity;  // the canvas that has the keyboard, if any
        glm::vec2              size { 0.f };        // of the screen, in pixels

        const Ui_Item * find (Entity entity) const;
    };

    /// What a phone covers at each side of the screen, in pixels.
    struct Ui_Margins
    {
        float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f;
    };

    /// The size of a text in units, wrapped at `width` if it is not 0; negative if it cannot be known.
    using Ui_Measure_Text = std::function< glm::vec2 (const Ui_Text & text, float width) >;

    /// Pixels of a unit of a canvas.
    float   canvas_scale  (const Ui_Canvas & canvas, const glm::vec2 & screen);

    Ui_Rect place_element (const Ui_Element & element, const Ui_Rect & parent, float scale);

    /// Changes the position and the size of an element so that it takes that rectangle.
    void    fit_element   (Ui_Element & element, const Ui_Rect & rect, const Ui_Rect & parent, float scale);

    /// Every visible element. `view_projection` places the ones that follow something of the world.
    /// `revealed` and the ones where it is are there even if they are hidden, to edit them.
    /// `safe` is for the canvases with a safe area, and without `measure` a text keeps the size of its element.
    Ui_Screen lay_out_ui (Registry & registry, const glm::vec2 & screen, const glm::mat4 * view_projection = nullptr, Entity revealed = null_entity,
                          const Ui_Margins & safe = {}, const Ui_Measure_Text & measure = {});

    /// The one that is reached from `from` in a direction (x to the right, y downwards), or null_entity.
    Entity find_neighbour (const std::vector< Ui_Item > & options, const Ui_Item & from, const glm::vec2 & direction);

}
