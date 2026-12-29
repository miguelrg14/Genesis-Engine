// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The functions of the engine that C# calls: objects and transforms here, the rest in Cs_Components.cpp and
// Cs_World.cpp. Each name is written once, in a list: the C# side is written from them (write_native_bindings).

#include "Cs_Table.hpp"

#include "components/Name.hpp"
#include "components/Scene_Tags.hpp"
#include "components/Transform.hpp"
#include "core/Log.hpp"
#include "core/Platform.hpp"
#include "scene/Scene.hpp"
#include "systems/Script_System.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <stdexcept>

namespace engine
{

    namespace
    {

        Cs_Runtime::State * active = nullptr;

        std::string text_of (const char * text, int size) { return std::string(text, std::size_t(size)); }

        int find_transform (Entity entity, Transform * & transform)
        {
            Registry & registry = cs_registry ();

            if (!registry.valid (entity)) return 1;

            transform = registry.try_get< Transform >(entity);
            return transform ? 0 : 2;
        }

        /// From the parents as they are now: `world` is the one of the last frame.
        void find_parents (const Transform & transform, glm::mat4 & matrix, glm::quat & rotation)
        {
            Registry & registry = cs_registry ();

            matrix   = glm::mat4(1.f);
            rotation = glm::quat(1.f, 0.f, 0.f, 0.f);

            Entity parent = transform.parent;

            for (int depth = 0; depth < 256 && registry.valid (parent); ++depth)
            {
                const Transform * above = registry.try_get< Transform >(parent);
                if (!above) break;

                matrix   = above->get_local_matrix () * matrix;
                rotation = above->rotation * rotation;
                parent   = above->parent;
            }
        }

        void write_log (int level, const char * text, int size)
        {
            const std::string line = text_of (text, size);

            if      (level == 0) log_info    ("%s", line.c_str ());
            else if (level == 1) log_warning ("%s", line.c_str ());
            else                 log_error   ("%s", line.c_str ());
        }

        void set_error (const char * text, int size)
        {
            if (active) active->last_error.assign (text, std::size_t(size));
        }

        int get_error (Cs_Value * value)
        {
            const std::string & failure = cs_state ().failure;

            value->data  = failure.data ();
            value->count = int(failure.size ());
            return 0;
        }

        int is_alive (Entity entity)
        {
            return active && active->registry && active->registry->valid (entity) ? 0 : 1;
        }

        int find (const char * name, int size, Entity * found)
        {
            Cs_Runtime::State & state = cs_state ();

            if (!state.scene) return 1;

            *found = state.scene->find (text_of (name, size));
            return cs_registry ().valid (*found) ? 0 : 1;
        }

        int write_entities (const std::vector< Entity > & found, Entity * out, int capacity, int * count)
        {
            *count = int(found.size ());
            std::copy_n (found.begin (), std::min< std::size_t > (found.size (), std::size_t(capacity)), out);
            return 0;
        }

        int find_all (const char * name, int size, Entity * out, int capacity, int * count)
        {
            const std::string wanted = text_of (name, size);

            std::vector< Entity > found;
            cs_registry ().view< Name >().each ([&] (Entity entity, Name & each) { if (each.value == wanted) found.push_back (entity); });

            return write_entities (found, out, capacity, count);
        }

        int get_name (Entity entity, Cs_Value * value)
        {
            if (is_alive (entity)) return 1;

            const Name * name = cs_registry ().try_get< Name >(entity);

            value->data  = name ? name->value.data () : "";
            value->count = name ? int(name->value.size ()) : 0;
            return 0;
        }

        int set_name (Entity entity, const char * text, int size)
        {
            if (is_alive (entity)) return 1;

            Name * name = cs_registry ().try_get< Name >(entity);

            if (!name) name = &cs_registry ().add< Name >(entity);
            name->value.assign (text, std::size_t(size));
            return 0;
        }

        template< auto Member, typename Value >
        int get_local (Entity entity, Value * value)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            *value = transform->*Member;
            return 0;
        }

        template< auto Member, typename Value >
        int set_local (Entity entity, const Value * value)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            transform->*Member = *value;
            return 0;
        }

        int get_world (Entity entity, glm::vec3 * position, glm::quat * rotation)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::mat4 matrix;
            glm::quat turn;
            find_parents (*transform, matrix, turn);

            *position = glm::vec3(matrix * glm::vec4(transform->position, 1.f));
            *rotation = turn * transform->rotation;
            return 0;
        }

        int set_world_position (Entity entity, const glm::vec3 * position)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::mat4 matrix;
            glm::quat turn;
            find_parents (*transform, matrix, turn);

            transform->position = glm::vec3(glm::inverse (matrix) * glm::vec4(*position, 1.f));
            return 0;
        }

        int set_world_rotation (Entity entity, const glm::quat * rotation)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::mat4 matrix;
            glm::quat turn;
            find_parents (*transform, matrix, turn);

            transform->rotation = glm::inverse (turn) * *rotation;
            return 0;
        }

        int get_parent (Entity entity, Entity * parent)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            *parent = cs_registry ().valid (transform->parent) ? transform->parent : null_entity;
            return 0;
        }

        int change_parent (Entity entity, Entity parent, int keeps_world)
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::vec3 position;
            glm::quat rotation;
            get_world (entity, &position, &rotation);

            set_parent (cs_registry (), entity, parent);

            if (keeps_world) { set_world_position (entity, &position); set_world_rotation (entity, &rotation); }

            return 0;
        }

        int get_children (Entity entity, Entity * out, int capacity, int * count)
        {
            if (is_alive (entity)) return 1;

            return write_entities (children_of (cs_registry (), entity), out, capacity, count);
        }

        int destroy_object (Entity entity)
        {
            Cs_Runtime::State & state = cs_state ();

            if (state.scripts && cs_registry ().valid (entity)) state.scripts->request_destroy (entity);
            return 0;
        }

        int instantiate (const char * path, int size, const glm::vec3 * position, const glm::quat * rotation, Entity parent, Entity * made)
        {
            Cs_Runtime::State & state = cs_state ();
            const std::string   file  = text_of (path, size);

            std::error_code error;

            if (file.find ("..") != std::string::npos || !std::filesystem::is_regular_file (platform::from_utf8 (state.assets + file), error))
            {
                throw std::runtime_error ("there is no prefab '" + file + "'");
            }

            if (!state.scene) throw std::runtime_error ("there is no scene");

            const Entity root     = state.scene->instantiate (file);
            Registry   & registry = cs_registry ();

            registry.add< Transient >(root);

            if (registry.has< Transform >(root))
            {
                if (registry.valid (parent)) set_parent (registry, root, parent);
                if (position) set_world_position (root, position);
                if (rotation) set_world_rotation (root, rotation);
            }

            *made = root;
            return 0;
        }

        int load_scene (const char * path, int size)
        {
            Cs_Runtime::State & state = cs_state ();
            const std::string   file  = text_of (path, size);

            std::error_code error;

            if (file.find ("..") != std::string::npos || !std::filesystem::is_regular_file (platform::from_utf8 (state.assets + file), error))
            {
                throw std::runtime_error ("there is no scene '" + file + "'");
            }

            state.next_scene = file;
            return 0;
        }

        const std::vector< Cs_Entry > & entries ()
        {
            static const std::vector< Cs_Entry > list = []
            {
                std::vector< Cs_Entry > made
                {
                    cs_entry< &write_log >          ("log"),
                    cs_entry< &set_error >          ("set_error"),
                    cs_entry< &get_error >          ("get_error"),
                    cs_entry< &is_alive >           ("is_alive"),
                    cs_entry< &find >               ("find"),
                    cs_entry< &find_all >           ("find_all"),
                    cs_entry< &get_name >           ("get_name"),
                    cs_entry< &set_name >           ("set_name"),
                    cs_entry< &get_local< &Transform::position, glm::vec3 > > ("get_local_position"),
                    cs_entry< &set_local< &Transform::position, glm::vec3 > > ("set_local_position"),
                    cs_entry< &get_local< &Transform::rotation, glm::quat > > ("get_local_rotation"),
                    cs_entry< &set_local< &Transform::rotation, glm::quat > > ("set_local_rotation"),
                    cs_entry< &get_local< &Transform::scale,    glm::vec3 > > ("get_local_scale"),
                    cs_entry< &set_local< &Transform::scale,    glm::vec3 > > ("set_local_scale"),
                    cs_entry< &get_world >          ("get_world"),
                    cs_entry< &set_world_position > ("set_world_position"),
                    cs_entry< &set_world_rotation > ("set_world_rotation"),
                    cs_entry< &get_parent >         ("get_parent"),
                    cs_entry< &change_parent >      ("set_parent"),
                    cs_entry< &get_children >       ("get_children"),
                    cs_entry< &destroy_object >     ("destroy"),
                    cs_entry< &instantiate >        ("instantiate"),
                    cs_entry< &load_scene >         ("load_scene"),
                };

                for (const Cs_Entry & each : cs_component_entries ()) made.push_back (each);
                for (const Cs_Entry & each : cs_world_entries     ()) made.push_back (each);

                return made;
            }
            ();

            return list;
        }

    }

    Cs_Scope::Cs_Scope (Cs_Runtime::State & state) : before(active) { active = &state; }
    Cs_Scope::~Cs_Scope () { active = before; }

    Cs_Runtime::State & cs_state ()
    {
        if (!active) throw std::runtime_error ("the engine is not running scripts");
        return *active;
    }

    Registry & cs_registry ()
    {
        if (!cs_state ().registry) throw std::runtime_error ("there is no scene");
        return *active->registry;
    }

    void cs_fail (const char * message) noexcept
    {
        if (active) active->failure = message;
    }

    std::vector< void * > make_native_table ()
    {
        std::vector< void * > table;
        for (const Cs_Entry & each : entries ()) table.push_back (each.function);
        return table;
    }

    std::string write_native_bindings ()
    {
        std::string text = "// Copyright (c) 2026 Miguel Rodriguez Gallego\r\n"
                           "// This code is released under the MIT License.\r\n"
                           "\r\n"
                           "// Written from Cs_Table.cpp by Genesis_Engine_Tests.exe --write-bindings. Do not edit.\r\n"
                           "\r\n"
                           "using System.Runtime.InteropServices;\r\n"
                           "\r\n"
                           "namespace Genesis\r\n"
                           "{\r\n"
                           "    [StructLayout(LayoutKind.Sequential)]\r\n"
                           "    internal unsafe struct Native\r\n"
                           "    {\r\n";

        for (const Cs_Entry & each : entries ()) text += "        public " + each.type + " " + each.name + ";\r\n";

        return text + "    }\r\n}\r\n";
    }

}
