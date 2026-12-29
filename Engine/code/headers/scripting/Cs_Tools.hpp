// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>


namespace engine
{

    class Type_Registry;

    // The parts of the support of C# that need neither .NET nor a runtime.

    /// The folder of `folder` with the highest version in its name ("10.0.16" is above "9.0.23"), of that major
    /// one if it is not 0. Empty if there is none.
    std::filesystem::path find_highest_version (const std::filesystem::path & folder, int major = 0);

    /// The folder where .NET is: DOTNET_ROOT if it is set, and then only that one, or the one installed. Empty if there is none.
    std::filesystem::path find_dotnet_root ();

    struct Compiler_Message
    {
        bool        is_error = true;
        std::string file;                               // inside the assets; empty if it is of no file
        std::string text;                               // "scripts/Door.cs:12: text (CS0103)"
    };

    /// A line of the compiler of C#. Nothing if it is not an error or a warning. `assets` ends with '/'.
    std::optional< Compiler_Message > read_compiler_message (std::string_view line, std::string_view assets);

    /// "my door" is "MyDoor".
    std::string make_class_name (std::string_view name);

    /// Why a class cannot be called like that, in plain words. Empty if it can.
    std::string find_class_name_problem (std::string_view name);

    /// What Scripting/Generated/Native.g.cs has to say: the table of functions that C# calls.
    std::string write_native_bindings ();

    /// What Scripting/Generated/Components.g.cs has to say: a class for each component of the engine.
    std::string write_component_bindings ();

    /// The same for the components that a game has added. Empty without any.
    std::string write_game_bindings (const Type_Registry & types);

}
