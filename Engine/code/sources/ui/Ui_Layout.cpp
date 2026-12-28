// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "ui/Ui_Layout.hpp"

#include "components/Scene_Tags.hpp"
#include "components/Transform.hpp"
#include "components/Ui_Components.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <tuple>

namespace engine
{

    const Ui_Item * Ui_Screen::find (Entity entity) const
    {
        const auto found = std::ranges::find (items, entity, &Ui_Item::entity);
        return found != items.end () ? &*found : nullptr;
    }

    float canvas_scale (const Ui_Canvas & canvas, const glm::vec2 & screen)
    {
        const glm::vec2 ratio = screen / glm::max (canvas.reference, glm::vec2(1.f));

        switch (canvas.scaling)
        {
            case Ui_Scaling::width:  return ratio.x;
            case Ui_Scaling::height: return ratio.y;
            case Ui_Scaling::pixels: return 1.f;

            case Ui_Scaling::mix:
            {
                // In logarithms, so that twice as wide and half as high is the same size.
                const float match = std::clamp (canvas.match, 0.f, 1.f);
                return std::pow (ratio.x, 1.f - match) * std::pow (ratio.y, match);
            }

            default: return std::min (ratio.x, ratio.y);
        }
    }

    Ui_Rect place_element (const Ui_Element & element, const Ui_Rect & parent, float scale)
    {
        const glm::vec2 from = parent.position + parent.size * element.anchor_min;
        const glm::vec2 to   = parent.position + parent.size * element.anchor_max;
        const glm::vec2 size = glm::max (to - from + element.size * scale, glm::vec2(0.f));

        const glm::vec2 anchor = glm::mix (from, to, element.pivot);

        return { anchor + element.position * scale - size * element.pivot, size };
    }

    void fit_element (Ui_Element & element, const Ui_Rect & rect, const Ui_Rect & parent, float scale)
    {
        const glm::vec2 from   = parent.position + parent.size * element.anchor_min;
        const glm::vec2 to     = parent.position + parent.size * element.anchor_max;
        const glm::vec2 anchor = glm::mix (from, to, element.pivot);

        element.size     = (rect.size - (to - from)) / scale;
        element.position = (rect.position + rect.size * element.pivot - anchor) / scale;
    }

    namespace
    {

        struct Node
        {
            Entity             entity;
            Entity             parent;              // null_entity: directly in the screen
            const Ui_Element * element;
        };

        /// What an element wants in an axis, in units.
        struct Range
        {
            float minimum   = 0.f;
            float preferred = 0.f;
            float flexible  = 0.f;
        };

        /// Gives each one its length in `room`. `left` is what nobody takes.
        std::vector< float > share (const std::vector< Range > & ranges, float room, float & left)
        {
            float minimum = 0.f, preferred = 0.f, flexible = 0.f;

            for (const Range & range : ranges)
            {
                minimum   += range.minimum;
                preferred += range.preferred;
                flexible  += range.flexible;
            }

            const float free   = room - preferred;
            const float shrink = free < 0.f && preferred > minimum ? std::min (-free / (preferred - minimum), 1.f) : 0.f;
            const float grow   = free > 0.f && flexible > 0.f ? free / flexible : 0.f;

            left = grow > 0.f ? 0.f : std::max (free, 0.f);

            std::vector< float > lengths;

            for (const Range & range : ranges) lengths.push_back (range.preferred - (range.preferred - range.minimum) * shrink + range.flexible * grow);

            return lengths;
        }

        int columns_of (const Ui_Grid & grid, float width, std::size_t count)
        {
            if (grid.columns > 0) return grid.columns;

            const float step = grid.cell.x + grid.spacing.x;
            const int   fit  = step > 0.f ? int((width - grid.padding * 2.f + grid.spacing.x) / step + 0.001f) : int(count);

            return std::max (fit, 1);
        }

        class Layout
        {
            Registry        & registry;
            const glm::vec2   screen;
            const glm::mat4 * view_projection;
            const Ui_Margins        safe;
            const Ui_Measure_Text & measure_text;

            std::vector< Node >   nodes;            // sorted by parent, and then by order
            std::vector< Entity > revealed;
            Ui_Screen             result;

        public:

            Layout (Registry & given_registry, const glm::vec2 & given_screen, const glm::mat4 * given_matrix, Entity to_reveal,
                    const Ui_Margins & given_safe, const Ui_Measure_Text & given_measure)
            :
                registry       (given_registry),
                screen         (given_screen  ),
                view_projection(given_matrix  ),
                safe           (given_safe    ),
                measure_text   (given_measure )
            {
                while (registry.has< Transform >(to_reveal) && revealed.size () < 32)
                {
                    revealed.push_back (to_reveal);
                    to_reveal = registry.get< Transform >(to_reveal).parent;
                }
            }

            Ui_Screen run ()
            {
                registry.view< Transform, Ui_Element >().each ([this] (Entity entity, const Transform & transform, const Ui_Element & element)
                {
                    if (registry.has< Editor_Hidden >(entity)) return;

                    const bool inside = registry.has< Ui_Element >(transform.parent) || registry.has< Ui_Canvas >(transform.parent);

                    nodes.push_back ({ entity, inside ? transform.parent : null_entity, &element });
                });

                std::ranges::sort (nodes, {}, [] (const Node & node) { return std::tuple(node.parent, node.element->order, entity::index_of (node.entity)); });

                struct Root { Entity entity; Ui_Canvas canvas; };

                std::vector< Root > roots { { null_entity, {} } };                      // for elements without a canvas

                registry.view< Ui_Canvas >().each ([&] (Entity entity, const Ui_Canvas & canvas) { if (!registry.has< Editor_Hidden >(entity) && is_visible (entity, canvas.visible)) roots.push_back ({ entity, canvas }); });

                std::sort (roots.begin () + 1, roots.end (), [] (const Root & a, const Root & b)
                {
                    return std::tuple(a.canvas.order, entity::index_of (a.entity)) < std::tuple(b.canvas.order, entity::index_of (b.entity));
                });

                for (const Root & root : roots)
                {
                    Ui_Item item;
                    item.entity = item.canvas = root.entity;
                    item.rect   = { { 0.f, 0.f }, screen };
                    item.scale  = canvas_scale (root.canvas, screen);

                    if (root.canvas.safe_area) item.rect = { { safe.left, safe.top }, glm::max (screen - glm::vec2(safe.left + safe.right, safe.top + safe.bottom), glm::vec2(0.f)) };

                    if (root.canvas.menu) result.menu = root.entity;

                    place_children (item, item.clip, 0);
                }

                result.size = screen;

                return std::move(result);
            }

        private:

            auto children_of (Entity parent) const { return std::ranges::equal_range (nodes, parent, {}, &Node::parent); }

            bool is_visible (Entity entity, bool visible) const { return visible || std::ranges::find (revealed, entity) != revealed.end (); }

            std::vector< const Node * > shown_children (Entity parent) const
            {
                std::vector< const Node * > shown;

                for (const Node & child : children_of (parent)) if (is_visible (child.entity, child.element->visible)) shown.push_back (&child);

                return shown;
            }

            /// What it takes in an axis (0 across the screen, 1 down). `width` is the one it has, for the axis 1.
            Range measure (const Node & node, int axis, float width, int depth) const
            {
                const float own = natural_length (node, axis, width, depth);

                Range range { own, own, 0.f };

                if (const Ui_Size * size = registry.try_get< Ui_Size >(node.entity))
                {
                    range.minimum   = size->minimum[axis];
                    range.preferred = std::max (size->preferred[axis] >= 0.f ? size->preferred[axis] : own, range.minimum);
                    range.flexible  = std::max (size->flexible[axis], 0.f);
                }

                return range;
            }

            /// Its size, or the one of what it has: a list or a grid that fits, or anything with Ui_Fit.
            float natural_length (const Node & node, int axis, float width, int depth) const
            {
                const float own = node.element->size[axis];

                if (depth > 32) return own;

                const Ui_List * list = registry.try_get< Ui_List >(node.entity);
                const Ui_Grid * grid = registry.try_get< Ui_Grid >(node.entity);
                const Ui_Fit  * fit  = registry.try_get< Ui_Fit  >(node.entity);

                const bool fits  = fit && (axis == 0 ? fit->width : fit->height);
                const bool along = list && axis == (list->vertical ? 1 : 0);

                if (!fits && !(along && list->fit) && !(grid && grid->fit && axis == 1)) return own;

                if (fits && !list && !grid && measure_text)
                {
                    if (const Ui_Text * text = registry.try_get< Ui_Text >(node.entity))
                    {
                        const float length = measure_text (*text, axis == 1 && text->wrap ? width : 0.f)[axis];
                        return length >= 0.f ? length : own;
                    }
                }

                const std::vector< const Node * > children = shown_children (node.entity);

                if (children.empty ()) return own;                                      // empty, it can still be seen in the editor

                if (grid)
                {
                    const int columns = axis == 0 ? (grid->columns > 0 ? grid->columns : int(children.size ())) : columns_of (*grid, width, children.size ());
                    const int count   = axis == 0 ? columns : (int(children.size ()) + columns - 1) / columns;

                    return grid->padding * 2.f + float(count) * grid->cell[axis] + float(count - 1) * grid->spacing[axis];
                }

                const std::vector< float > widths = axis == 1 ? child_widths (node.entity, children, width, depth) : std::vector< float >(children.size (), 0.f);

                float sum = 0.f, largest = 0.f;

                for (std::size_t i = 0; i < children.size (); ++i)
                {
                    const float length = measure (*children[i], axis, widths[i], depth + 1).preferred;

                    sum    += length;
                    largest = std::max (largest, length);
                }

                if (!list) return largest;

                return list->padding * 2.f + (along ? sum + list->spacing * float(children.size () - 1) : largest);
            }

            /// The width that each child has inside a parent of that width, needed to know how high it is.
            std::vector< float > child_widths (Entity parent, const std::vector< const Node * > & children, float width, int depth) const
            {
                const Ui_List * list = registry.try_get< Ui_List >(parent);
                const Ui_Grid * grid = registry.try_get< Ui_Grid >(parent);

                if (list && !list->vertical)
                {
                    std::vector< Range > ranges;
                    for (const Node * child : children) ranges.push_back (measure (*child, 0, 0.f, depth + 1));

                    float left = 0.f;
                    return share (ranges, width - list->padding * 2.f - list->spacing * float(children.size () - 1), left);
                }

                std::vector< float > widths;

                for (const Node * child : children)
                {
                    const Ui_Element & element = *child->element;

                    if      (list) widths.push_back (list->stretch ? std::max (width - list->padding * 2.f, 0.f) : measure (*child, 0, 0.f, depth + 1).preferred);
                    else if (grid) widths.push_back (grid->cell.x);
                    else           widths.push_back (std::max ((element.anchor_max.x - element.anchor_min.x) * width + natural_length (*child, 0, 0.f, depth + 1), 0.f));
                }

                return widths;
            }

            void place_children (const Ui_Item & parent, const Ui_Rect & clip, int depth)
            {
                if (depth > 32) return;                                                 // a parent inside its own child

                const std::vector< const Node * > children = shown_children (parent.entity);

                if (children.empty ()) return;

                const Ui_List * list = registry.try_get< Ui_List >(parent.entity);
                const Ui_Grid * grid = list ? nullptr : registry.try_get< Ui_Grid >(parent.entity);

                const glm::vec2            units  = parent.rect.size / std::max (parent.scale, 0.0001f);
                const std::vector< float > widths = child_widths (parent.entity, children, units.x, depth);

                // In a list, how long each one is and where the first one starts.

                const int            along = list && list->vertical ? 1 : 0, across = 1 - along;
                std::vector< float > lengths;
                float                cursor = 0.f;

                if (list)
                {
                    std::vector< Range > ranges;
                    for (std::size_t i = 0; i < children.size (); ++i) ranges.push_back (measure (*children[i], along, widths[i], 0));

                    float left = 0.f;
                    lengths = share (ranges, units[along] - list->padding * 2.f - list->spacing * float(children.size () - 1), left);
                    cursor  = (list->padding + left * list->align) * parent.scale;
                }

                const int columns = grid ? columns_of (*grid, units.x, children.size ()) : 1;

                for (std::size_t i = 0; i < children.size (); ++i)
                {
                    const Node & node = *children[i];

                    Ui_Item item;
                    item.entity  = node.entity;
                    item.canvas  = parent.canvas;
                    item.parent  = parent.rect;
                    item.clip    = clip;
                    item.scale   = parent.scale;
                    item.opacity = parent.opacity * node.element->opacity;

                    Ui_Element element = *node.element;

                    if (list)
                    {
                        const float padding = list->padding * parent.scale;
                        const float room    = parent.rect.size[across] - padding * 2.f;

                        item.placed            = true;
                        item.rect.size[along]  = lengths[i] * parent.scale;
                        item.rect.size[across] = list->stretch ? std::max (room, 0.f) : measure (node, across, widths[i], 0).preferred * parent.scale;

                        item.rect.position[along]  = parent.rect.position[along] + cursor;
                        item.rect.position[across] = parent.rect.position[across] + padding + (room - item.rect.size[across]) * element.pivot[across];

                        cursor += item.rect.size[along] + list->spacing * parent.scale;
                    }
                    else if (grid)
                    {
                        const glm::vec2 cell (float(int(i) % columns), float(int(i) / columns));

                        item.placed = true;
                        item.rect   = { parent.rect.position + (glm::vec2(grid->padding) + cell * (grid->cell + grid->spacing)) * parent.scale, grid->cell * parent.scale };
                    }
                    else
                    {
                        if (const Ui_Follow * follow = registry.try_get< Ui_Follow >(node.entity); follow && view_projection && registry.has< Transform >(follow->target))
                        {
                            const glm::vec4 at = *view_projection * glm::vec4(registry.get< Transform >(follow->target).get_world_position () + follow->offset, 1.f);

                            if (at.w < 0.05f) continue;                                 // behind the camera

                            const glm::vec2 device = glm::vec2(at) / at.w;

                            item.placed = true;
                            item.parent = { glm::vec2(device.x * 0.5f + 0.5f, 0.5f - device.y * 0.5f) * screen, glm::vec2(0.f) };
                        }

                        element.size = { natural_length (node, 0, 0.f, 0), natural_length (node, 1, widths[i], 0) };
                        item.rect    = place_element (element, item.parent, item.scale);
                    }

                    if (const Ui_Button * button = registry.try_get< Ui_Button >(node.entity))
                    {
                        // Around its center, with what is inside.
                        const float     grown  = 1.f + 0.05f * button->hover - 0.07f * button->press;
                        const glm::vec2 center = item.rect.center ();

                        item.scale        *= grown;
                        item.rect.size    *= grown;
                        item.rect.position = center - item.rect.size * 0.5f;
                    }

                    const std::size_t index = result.items.size ();

                    result.items.push_back (item);

                    if (const Ui_Scroll * scroll = registry.try_get< Ui_Scroll >(node.entity)) place_scrolled (index, *scroll, depth);
                    else                                                                       place_children (item, item.clip, depth + 1);

                    result.items[index].end = result.items.size ();
                }
            }

            /// What is inside is moved by the offset, which cannot go further than what there is.
            void place_scrolled (std::size_t index, const Ui_Scroll & scroll, int depth)
            {
                const Ui_Item frame = result.items[index];

                const glm::vec2 top_left = glm::max (frame.clip.position, frame.rect.position);
                const Ui_Rect   clip     { top_left, glm::max (glm::min (frame.clip.end (), frame.rect.end ()) - top_left, glm::vec2(0.f)) };

                const glm::vec2 allowed (scroll.horizontal ? 1.f : 0.f, scroll.vertical ? 1.f : 0.f);

                const Ui_List * list    = registry.try_get< Ui_List >(frame.entity);
                const Ui_Grid * grid    = registry.try_get< Ui_Grid >(frame.entity);
                const float     padding = list ? list->padding : grid ? grid->padding : 0.f;

                glm::vec2 offset = glm::max (scroll.offset, glm::vec2(0.f)) * allowed;
                glm::vec2 limit (0.f);

                // Again if the offset was further than the end: only then.
                for (int pass = 0; pass < 2; ++pass)
                {
                    result.items.resize (index + 1);

                    Ui_Item moved = frame;
                    moved.rect.position -= offset * frame.scale;

                    place_children (moved, clip, depth + 1);

                    glm::vec2 end = moved.rect.position;

                    for (std::size_t i = index + 1; i < result.items.size (); ++i)
                    {
                        if (registry.get< Transform >(result.items[i].entity).parent == frame.entity) end = glm::max (end, result.items[i].rect.end () + padding * frame.scale);
                    }

                    limit = glm::max ((end - moved.rect.position - frame.rect.size) / std::max (frame.scale, 0.0001f), glm::vec2(0.f)) * allowed;

                    const glm::vec2 kept = glm::min (offset, limit);

                    if (glm::distance (kept, offset) < 0.001f) break;

                    offset = kept;
                }

                result.items[index].scroll     = offset;
                result.items[index].scroll_max = limit;
            }
        };

    }

    Ui_Screen lay_out_ui (Registry & registry, const glm::vec2 & screen, const glm::mat4 * view_projection, Entity revealed,
                          const Ui_Margins & safe, const Ui_Measure_Text & measure)
    {
        return Layout (registry, screen, view_projection, revealed, safe, measure).run ();
    }

    Entity find_neighbour (const std::vector< Ui_Item > & options, const Ui_Item & from, const glm::vec2 & direction)
    {
        Entity best     = null_entity;
        float  distance = 1e9f;

        for (const Ui_Item & option : options)
        {
            if (option.entity == from.entity) continue;

            // The gap between the two in that direction, and how far it is to the side.

            const glm::vec2 way    = option.rect.center () - from.rect.center ();
            const float     ahead  = glm::dot (way, direction);
            const glm::vec2 across = glm::vec2(std::abs (direction.y), std::abs (direction.x));
            const float     aside  = std::max (glm::dot (glm::abs (way), across) - glm::dot (option.rect.size + from.rect.size, across) * 0.5f, 0.f);

            if (ahead < 1.f || aside > ahead * 2.f) continue;

            const float cost = ahead + aside * 3.f + glm::dot (glm::abs (way), across) * 0.1f;

            if (cost < distance) { distance = cost; best = option.entity; }
        }

        return best;
    }

}
