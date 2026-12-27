// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Hierarchy_Tree.hpp"

#include "Look.hpp"
#include "components.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string_view>
#include <unordered_map>

namespace engine
{

    namespace
    {

        char lower (char c) { return char(std::tolower (std::uint8_t(c))); }

        bool contains (std::string_view text, std::string_view part)
        {
            return part.empty () || !std::ranges::search (text, part, [] (char a, char b) { return lower (a) == lower (b); }).empty ();
        }

        bool is_wanted (const Registry & registry, Entity entity, const Hierarchy_Filter & filter)
        {
            bool of_a_kind = false, one_of_them = false;

            for (std::size_t i = 0; i < filter.kinds.size (); ++i)
            {
                of_a_kind   |= filter.kinds[i];
                one_of_them |= filter.kinds[i] && is_of_kind (registry, entity, Object_Kind(i));
            }

            return (!of_a_kind || one_of_them) && contains (name_of (registry, entity), filter.text);
        }

        /// What it hangs from in the tree: its parent, or the folder it is in.
        Entity above (const Registry & registry, Entity entity)
        {
            const Transform * transform = registry.try_get< Transform >(entity);

            if (transform && registry.valid (transform->parent) && transform->parent != entity) return transform->parent;

            return folder_of (registry, entity);
        }

    }

    bool Hierarchy_Filter::is_active () const
    {
        return !text.empty () || std::ranges::find (kinds, true) != kinds.end ();
    }

    std::vector< Hierarchy_Row > build_hierarchy_rows (const Registry & registry, const Hierarchy_Filter & filter,
                                                       const std::unordered_set< Entity > & unfolded,
                                                       const std::unordered_set< Entity > & folded_in_filter)
    {
        const bool filtered = filter.is_active ();

        std::unordered_set< Entity >        matches, kept;
        std::unordered_map< Entity, int >   found_in;           // of a folder, the matches that are directly or deeper in it

        if (filtered)
        {
            registry.each ([&] (Entity entity)
            {
                if (!is_wanted (registry, entity, filter)) return;

                matches.insert (entity);

                // Up to one that is already kept: so each object is gone through once, and a loop ends.
                for (Entity each = entity; each != null_entity && kept.insert (each).second; each = above (registry, each)) {}

                if (registry.has< Scene_Folder >(entity)) return;

                Entity folder = folder_of (registry, entity);

                for (int i = 0; i < 64 && folder != null_entity; ++i, folder = folder_of (registry, folder)) ++found_in[folder];
            });
        }

        std::unordered_map< Entity, std::vector< Entity > > children, objects, folders;
        std::vector< Entity > roots;

        registry.each ([&] (Entity entity)
        {
            if (filtered && !kept.contains (entity)) return;

            const Transform * transform = registry.try_get< Transform >(entity);

            if      (registry.has< Scene_Folder >(entity))                                              folders[folder_of (registry, entity)].push_back (entity);
            else if (transform && registry.valid (transform->parent) && transform->parent != entity)   children[transform->parent].push_back (entity);
            else if (const Entity folder = folder_of (registry, entity); folder != null_entity)        objects[folder].push_back (entity);
            else                                                                                        roots.push_back (entity);
        });

        for (auto & [folder, inside] : folders)
        {
            std::ranges::stable_sort (inside, [&] (Entity a, Entity b)
            {
                const std::string first = name_of (registry, a), second = name_of (registry, b);

                return std::ranges::lexicographical_compare (first, second, [] (char x, char y) { return lower (x) < lower (y); });
            });
        }

        const auto is_open = [&] (Entity entity) { return filtered ? !folded_in_filter.contains (entity) : unfolded.contains (entity); };

        std::vector< Hierarchy_Row > rows;

        const auto add = [&] (const auto & self, Entity entity, int depth) -> void
        {
            const auto found = children.find (entity);

            rows.push_back ({ .entity = entity, .depth = depth, .has_children = found != children.end (), .matches = !filtered || matches.contains (entity) });

            if (found == children.end () || !is_open (entity) || depth > 64) return;

            for (const Entity child : found->second) self (self, child, depth + 1);
        };

        const auto count = [&] (const auto & self, Entity folder, int depth) -> int
        {
            int total = objects.contains (folder) ? int(objects.at (folder).size ()) : 0;

            if (folders.contains (folder) && depth < 64) for (const Entity inside : folders.at (folder)) total += self (self, inside, depth + 1);

            return total;
        };

        const auto add_folder = [&] (const auto & self, Entity folder, int depth, bool hidden, bool locked) -> void
        {
            const bool has_children = objects.contains (folder) || folders.contains (folder);
            const int  inside_it    = !filtered ? count (count, folder, 0) : found_in.contains (folder) ? found_in.at (folder) : 0;

            rows.push_back ({ folder, depth, has_children, true, inside_it, hidden, locked, !filtered || matches.contains (folder) });

            if (!has_children || !is_open (folder) || depth > 64) return;

            const Scene_Folder & data = registry.get< Scene_Folder >(folder);

            if (folders.contains (folder)) for (const Entity inside : folders.at (folder)) self (self, inside, depth + 1, hidden || data.hidden, locked || data.locked);
            if (objects.contains (folder)) for (const Entity object : objects.at (folder)) add (add, object, depth + 1);
        };

        if (folders.contains (null_entity)) for (const Entity folder : folders.at (null_entity)) add_folder (add_folder, folder, 0, false, false);

        for (const Entity root : roots) add (add, root, 0);

        return rows;
    }

}
