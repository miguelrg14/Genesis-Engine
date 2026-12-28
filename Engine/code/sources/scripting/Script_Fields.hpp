// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "scripting/Script_Value.hpp"

#include <string>
#include <vector>

namespace engine
{

    // What the scripts in Lua and in C# do the same way with their fields.

    /// Shows one value to the archive. A value of another kind keeps the one there is: it must not stop the whole scene.
    void visit_safely (Archive & archive, const std::string & file, const Script_Field & field, Script_Value & value);

    /// The slots for the fields that the file has now. A value stays if the field is still there with the same
    /// kind; one that was still the old first value takes the new one. `kept` is read into them and emptied.
    std::vector< Script_Slot > mix_slots (const std::vector< Script_Slot > & old, const std::vector< Script_Field > & fields,
                                          Kept_Fields & kept, const std::string & file);

}
