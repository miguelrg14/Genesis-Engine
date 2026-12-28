// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Json_Archive.hpp"

namespace engine
{

    /// The components of an entity that this version does not know, as their file has them: saving
    /// gives them back. It is not registered, so the editor does not show it.
    // shortcut: a reference to another entity inside one is not renumbered; needs the type to be known.
    struct Kept_Components
    {
        Json components = Json::object ();                  // by name
    };

}
