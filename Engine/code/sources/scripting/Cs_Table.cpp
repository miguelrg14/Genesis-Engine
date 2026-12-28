// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The functions of the engine that C# calls. Each name is written once, in the list at the end: the C# side
// is written from it (write_native_bindings).

#include "Cs_State.hpp"

#include "components/Name.hpp"
#include "components/Transform.hpp"
#include "core/Log.hpp"
#include "ecs/Registry.hpp"
#include "scene/Scene.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <string>

namespace engine
{

    namespace
    {

        // 0 good, 1 the object does not exist, 2 it has no such component, 3 error. Nothing is thrown to C#.

        Cs_Runtime::State * active = nullptr;

        int find_transform (Entity entity, Transform * & transform) noexcept
        {
            if (!active || !active->registry || !active->registry->valid (entity)) return 1;

            transform = active->registry->try_get< Transform >(entity);
            return transform ? 0 : 2;
        }

        /// From the parents as they are now: `world` is the one of the last frame.
        void find_parents (const Transform & transform, glm::mat4 & matrix, glm::quat & rotation) noexcept
        {
            matrix   = glm::mat4(1.f);
            rotation = glm::quat(1.f, 0.f, 0.f, 0.f);

            Entity parent = transform.parent;

            for (int depth = 0; depth < 256 && active->registry->valid (parent); ++depth)
            {
                const Transform * above = active->registry->try_get< Transform >(parent);
                if (!above) break;

                matrix   = above->get_local_matrix () * matrix;
                rotation = above->rotation * rotation;
                parent   = above->parent;
            }
        }

        void write_log (int level, const char * text, int size) noexcept
        {
            const std::string line(text, std::size_t(size));

            if      (level == 0) log_info    ("%s", line.c_str ());
            else if (level == 1) log_warning ("%s", line.c_str ());
            else                 log_error   ("%s", line.c_str ());
        }

        void set_error (const char * text, int size) noexcept
        {
            if (active) active->last_error.assign (text, std::size_t(size));
        }

        int is_alive (Entity entity) noexcept
        {
            return active && active->registry && active->registry->valid (entity) ? 0 : 1;
        }

        int find (const char * name, int size, Entity * found) noexcept
        {
            if (!active || !active->scene) return 1;

            *found = active->scene->find (std::string(name, std::size_t(size)));
            return active->registry->valid (*found) ? 0 : 1;
        }

        int get_name (Entity entity, Cs_Value * value) noexcept
        {
            if (is_alive (entity)) return 1;

            const Name * name = active->registry->try_get< Name >(entity);

            value->data  = name ? name->value.data () : "";
            value->count = name ? int(name->value.size ()) : 0;
            return 0;
        }

        int set_name (Entity entity, const char * text, int size) noexcept
        {
            if (is_alive (entity)) return 1;

            Name * name = active->registry->try_get< Name >(entity);

            if (!name) name = &active->registry->add< Name >(entity);
            name->value.assign (text, std::size_t(size));
            return 0;
        }

        template< auto Member, typename Value >
        int get_local (Entity entity, Value * value) noexcept
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            *value = transform->*Member;
            return 0;
        }

        template< auto Member, typename Value >
        int set_local (Entity entity, const Value * value) noexcept
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            transform->*Member = *value;
            return 0;
        }

        int get_world (Entity entity, glm::vec3 * position, glm::quat * rotation) noexcept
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

        int set_world_position (Entity entity, const glm::vec3 * position) noexcept
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::mat4 matrix;
            glm::quat turn;
            find_parents (*transform, matrix, turn);

            transform->position = glm::vec3(glm::inverse (matrix) * glm::vec4(*position, 1.f));
            return 0;
        }

        int set_world_rotation (Entity entity, const glm::quat * rotation) noexcept
        {
            Transform * transform = nullptr;
            if (const int status = find_transform (entity, transform)) return status;

            glm::mat4 matrix;
            glm::quat turn;
            find_parents (*transform, matrix, turn);

            transform->rotation = glm::inverse (turn) * *rotation;
            return 0;
        }

        // The types of C++ as C# writes them.

        template< typename T > constexpr const char * cs_type ();

        template<> constexpr const char * cs_type< void              > () { return "void";        }
        template<> constexpr const char * cs_type< int               > () { return "int";         }
        template<> constexpr const char * cs_type< Entity            > () { return "uint";        }
        template<> constexpr const char * cs_type< Entity *          > () { return "uint*";       }
        template<> constexpr const char * cs_type< const char *      > () { return "byte*";       }
        template<> constexpr const char * cs_type< Cs_Value *        > () { return "Value*";      }
        template<> constexpr const char * cs_type< glm::vec3 *       > () { return "Vector3*";    }
        template<> constexpr const char * cs_type< const glm::vec3 * > () { return "Vector3*";    }
        template<> constexpr const char * cs_type< glm::quat *       > () { return "Quaternion*"; }
        template<> constexpr const char * cs_type< const glm::quat * > () { return "Quaternion*"; }

        struct Entry
        {
            const char * name;
            std::string  type;
            void       * function;
        };

        template< typename Result, typename ... Arguments >
        Entry entry (const char * name, Result (* function) (Arguments ...) noexcept)
        {
            std::string type = "delegate* unmanaged[Cdecl]<";
            ((type += std::string(cs_type< Arguments > ()) + ", "), ...);
            type += cs_type< Result > ();

            return { name, type + ">", reinterpret_cast< void * >(function) };
        }

        const std::vector< Entry > & entries ()
        {
            static const std::vector< Entry > list
            {
                entry ("log",                &write_log),
                entry ("set_error",          &set_error),
                entry ("is_alive",           &is_alive),
                entry ("find",               &find),
                entry ("get_name",           &get_name),
                entry ("set_name",           &set_name),
                entry ("get_local_position", &get_local< &Transform::position, glm::vec3 >),
                entry ("set_local_position", &set_local< &Transform::position, glm::vec3 >),
                entry ("get_local_rotation", &get_local< &Transform::rotation, glm::quat >),
                entry ("set_local_rotation", &set_local< &Transform::rotation, glm::quat >),
                entry ("get_local_scale",    &get_local< &Transform::scale,    glm::vec3 >),
                entry ("set_local_scale",    &set_local< &Transform::scale,    glm::vec3 >),
                entry ("get_world",          &get_world),
                entry ("set_world_position", &set_world_position),
                entry ("set_world_rotation", &set_world_rotation),
            };

            return list;
        }

    }

    Cs_Scope::Cs_Scope (Cs_Runtime::State & state) : before(active) { active = &state; }
    Cs_Scope::~Cs_Scope () { active = before; }

    std::vector< void * > make_native_table ()
    {
        std::vector< void * > table;
        for (const Entry & each : entries ()) table.push_back (each.function);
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

        for (const Entry & each : entries ()) text += "        public " + each.type + " " + each.name + ";\r\n";

        return text + "    }\r\n}\r\n";
    }

}
