// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Scene_Folders.hpp"
#include "ecs/Registry.hpp"

#include <array>
#include <string>
#include <unordered_set>
#include <vector>

/// The rows of the hierarchy, without anything of the window.
namespace engine
{

    struct Hierarchy_Row
    {
        Entity entity;
        int    depth;
        bool   has_children;
        bool   is_folder = false;
        int    count     = 0;               // of a folder: its objects, and the ones of the folders inside
        bool   hidden    = false;           // of a folder: because of one above
        bool   locked    = false;
        bool   matches   = true;            // false: it is only there as the parent of one that does
    };

    struct Hierarchy_Filter
    {
        std::string text;                                                   // a part of the name, in any case

        std::array< bool, std::size_t(Object_Kind::count) > kinds {};       // any of them; none: every kind

        bool is_active () const;

        bool operator == (const Hierarchy_Filter & ) const = default;
    };

    /// The objects as a tree that follows Transform::parent, with the folders first and by name.
    ///
    /// With a filter, what matches is shown with all that is above it, and everything is open but what
    /// is in `folded_in_filter`; the number of a folder counts what matches. Without one, only what is
    /// in `unfolded` is open.
    std::vector< Hierarchy_Row > build_hierarchy_rows (const Registry & registry, const Hierarchy_Filter & filter,
                                                       const std::unordered_set< Entity > & unfolded,
                                                       const std::unordered_set< Entity > & folded_in_filter);

}
