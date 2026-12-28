// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The names of the classes of C#, taken from what is written in the editor.

#include "scripting/Cs_Tools.hpp"

#include <algorithm>
#include <cctype>

namespace engine
{

    std::string make_class_name (std::string_view name)
    {
        std::string result;
        bool        starts = true;                      // of a word

        for (const char each : name)
        {
            const auto c = static_cast< unsigned char >(each);

            // Accented letters, in UTF-8, can be part of a name of C#.
            if (c < 128 && !std::isalnum (c) && c != '_') { starts = true; continue; }

            result += starts && c < 128 ? char(std::toupper (c)) : each;
            starts  = false;
        }

        return result;
    }

    std::string find_class_name_problem (std::string_view name)
    {
        static constexpr std::string_view keywords[]
        {
            "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const", "continue",
            "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern", "false", "finally",
            "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock",
            "long", "namespace", "new", "null", "object", "operator", "out", "override", "params", "private", "protected",
            "public", "readonly", "ref", "return", "sbyte", "sealed", "short", "sizeof", "stackalloc", "static", "string",
            "struct", "switch", "this", "throw", "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort",
            "using", "virtual", "void", "volatile", "while", "Behaviour", "GameObject", "Transform"
        };

        if (name.empty ())                                                  return "Write a name";
        if (std::isdigit (static_cast< unsigned char >(name.front ())))     return "The name of a class cannot start with a number";
        if (std::ranges::find (keywords, name) != std::end (keywords))      return "That word is already used by C# or by the engine";

        return {};
    }

}
