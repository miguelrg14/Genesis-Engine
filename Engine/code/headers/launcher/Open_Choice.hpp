// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "core/Version.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace engine::launcher
{

    /// Something that can open a project: an installed version or a build of the user.
    struct Engine_Ref
    {
        std::string              name;                      // "3.0.0", or the one of the build
        std::optional< Version > version;                   // nothing: a build that does not say it
        bool                     is_build = false;
    };

    /// The one for new projects: the one of the user, or the newest final one, preview or build.
    const Engine_Ref * find_default (std::span< const Engine_Ref > engines, const std::string & chosen);

    struct Open_Choice
    {
        enum class Action { open, ask_newer, ask_older, nothing_installed };

        Action                   action = Action::nothing_installed;
        std::string              engine;                    // the name of the one that would open it
        std::optional< Version > made_with;
        bool                     needs_copy = false;
    };

    /// `made_with` is the field of the project; `wanted`, the engine of "Open with"; `accepted`, what the
    /// user said yes to before, as accept_text gives it.
    Open_Choice choose (const std::string & made_with, std::span< const Engine_Ref > engines, const std::string & default_engine,
                        const std::string & wanted = {}, const std::string & accepted = {});

    std::string accept_text (const std::string & made_with, const std::string & engine);

}
