// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

// Private to the engine: how a function of C++ gets into the table that C# calls. Each one answers with
// 0 good, 1 the object does not exist, 2 it has no such component or 3 error; nothing is thrown to C#.

#include "Cs_State.hpp"

#include "ecs/Registry.hpp"

#include <exception>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace engine
{

    struct Cs_Entry
    {
        const char * name;
        std::string  type;                              // as C# writes it
        void       * function;
    };

    /// The runtime that the functions of the table work on, and its scene. They throw without one.
    Cs_Runtime::State & cs_state    ();
    Registry          & cs_registry ();

    /// Keeps the text of an error for C# to read.
    void cs_fail (const char * message) noexcept;

    template< typename T > constexpr const char * cs_type ();

    template<> constexpr const char * cs_type< void              > () { return "void";        }
    template<> constexpr const char * cs_type< int               > () { return "int";         }
    template<> constexpr const char * cs_type< float             > () { return "float";       }
    template<> constexpr const char * cs_type< int *             > () { return "int*";        }
    template<> constexpr const char * cs_type< float *           > () { return "float*";      }
    template<> constexpr const char * cs_type< Entity            > () { return "uint";        }
    template<> constexpr const char * cs_type< Entity *          > () { return "uint*";       }
    template<> constexpr const char * cs_type< const char *      > () { return "byte*";       }
    template<> constexpr const char * cs_type< Cs_Value *        > () { return "Value*";      }
    template<> constexpr const char * cs_type< const Cs_Value *  > () { return "Value*";      }
    template<> constexpr const char * cs_type< const Cs_Pair *   > () { return "Pair*";       }
    template<> constexpr const char * cs_type< Cs_Hit *          > () { return "Hit*";        }
    template<> constexpr const char * cs_type< Cs_Mouse *        > () { return "Mouse*";      }
    template<> constexpr const char * cs_type< glm::vec2 *       > () { return "Vector2*";    }
    template<> constexpr const char * cs_type< glm::vec3 *       > () { return "Vector3*";    }
    template<> constexpr const char * cs_type< const glm::vec3 * > () { return "Vector3*";    }
    template<> constexpr const char * cs_type< glm::quat *       > () { return "Quaternion*"; }
    template<> constexpr const char * cs_type< const glm::quat * > () { return "Quaternion*"; }

    template< auto Function, typename Result, typename ... Arguments >
    Result cs_guarded (Arguments ... arguments) noexcept
    {
        try
        {
            return Function (arguments...);
        }
        catch (const std::exception & exception)
        {
            cs_fail (exception.what ());
        }

        if constexpr (!std::is_void_v< Result >) return Result(3);
    }

    template< auto Function, typename Result, typename ... Arguments >
    Cs_Entry cs_wrap (const char * name, Result (*) (Arguments ...))
    {
        std::string type = "delegate* unmanaged[Cdecl]<";
        ((type += std::string(cs_type< Arguments > ()) + ", "), ...);
        type += cs_type< Result > ();

        return { name, type + ">", reinterpret_cast< void * >(&cs_guarded< Function, Result, Arguments ... >) };
    }

    template< auto Function >
    Cs_Entry cs_entry (const char * name) { return cs_wrap< Function > (name, Function); }

    std::vector< Cs_Entry > cs_component_entries ();    // Cs_Components.cpp
    std::vector< Cs_Entry > cs_world_entries     ();    // Cs_World.cpp

}
