// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <components.hpp>
#include <editor/Hierarchy_Tree.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace engine;

namespace
{

    struct Tree_World
    {
        Registry                     registry;
        std::unordered_set< Entity > unfolded, folded;
        Hierarchy_Filter             filter;

        Entity named (const std::string & name, Entity parent = null_entity)
        {
            const Entity entity = registry.create ();
            registry.add< Name      >(entity, name);
            registry.add< Transform >(entity).parent = parent;
            return entity;
        }

        Entity folder (const std::string & name, Entity inside = null_entity)
        {
            const Entity entity = registry.create ();
            registry.add< Name         >(entity, name);
            registry.add< Scene_Folder >(entity);
            put_in_folder (registry, entity, inside);
            return entity;
        }

        std::vector< Hierarchy_Row > rows () const { return build_hierarchy_rows (registry, filter, unfolded, folded); }

        /// "Car .Wheel (Car)": a dot for each level, and in brackets what is only there as a parent.
        std::string text () const
        {
            std::string result;

            for (const Hierarchy_Row & row : rows ())
            {
                const std::string name = registry.get< Name >(row.entity).value;

                if (!result.empty ()) result += ' ';
                result += std::string(std::size_t(row.depth), '.') + (row.matches ? name : "(" + name + ")");
            }

            return result;
        }
    };

    /// "Car", with "Body", with "Antenna"; and "Tree" with "Leaf".
    struct Garden : Tree_World
    {
        Entity car     = named ("Car");
        Entity body    = named ("Body", car);
        Entity antenna = named ("Antenna", body);
        Entity tree    = named ("Tree");
        Entity leaf    = named ("Leaf", tree);
    };

}

TEST (without_a_filter_only_unfolded_objects_are_open)
{
    Garden world;

    CHECK (world.text () == "Car Tree");

    world.unfolded.insert (world.car);
    world.folded  .insert (world.car);                // it is of the filter: nothing changes

    CHECK (world.text () == "Car .Body Tree");
    CHECK (world.rows ()[0].has_children);
    CHECK (world.rows ()[1].has_children);
}

TEST (a_filter_keeps_the_parents_of_what_matches)
{
    Garden world;

    world.filter.text = "ANT";

    CHECK (world.text () == "(Car) .(Body) ..Antenna");
    CHECK (world.rows ()[1].has_children);
    CHECK (!world.rows ()[2].has_children);
}

TEST (a_filter_keeps_the_order_of_the_tree)
{
    Garden world;

    world.filter.text = "a";                          // Car, Antenna and Leaf, not Body nor Tree

    CHECK (world.text () == "Car .(Body) ..Antenna (Tree) .Leaf");
}

TEST (an_interface_stays_a_tree_when_filtered)
{
    Tree_World world;

    const Entity canvas = world.named ("Canvas");
    const Entity panel  = world.named ("Panel", canvas);
    const Entity button = world.named ("Button", panel);
    world.named ("Cube");

    world.registry.add< Ui_Canvas  >(canvas);
    world.registry.add< Ui_Element >(panel);
    world.registry.add< Ui_Element >(button);

    world.filter.kinds[std::size_t(Object_Kind::ui)] = true;
    CHECK (world.text () == "Canvas .Panel ..Button");

    world.filter.text = "button";                     // the kind and the text: both
    CHECK (world.text () == "(Canvas) .(Panel) ..Button");
}

TEST (folders_of_what_matches_are_shown)
{
    Tree_World world;

    const Entity level  = world.folder ("Level");
    const Entity lights = world.folder ("Lamps", level);
    const Entity other  = world.folder ("Other");
    const Entity post   = world.named ("Post");
    const Entity bulb   = world.named ("Bulb", post);
    const Entity crate  = world.named ("Crate");

    put_in_folder (world.registry, post,  lights);
    put_in_folder (world.registry, crate, other);

    world.filter.text = "bulb";

    CHECK (world.text () == "(Level) .(Lamps) ..(Post) ...Bulb");

    // The number counts what matches, not the objects of the folder.
    CHECK (world.rows ()[0].count == 1);
    CHECK (world.rows ()[1].count == 1);
    CHECK (world.registry.valid (bulb));
}

TEST (what_is_folded_in_a_filter_stays_folded)
{
    Garden world;

    world.filter.text = "a";
    world.folded.insert (world.car);

    CHECK (world.text () == "Car (Tree) .Leaf");
    CHECK (world.rows ()[0].has_children);
}
