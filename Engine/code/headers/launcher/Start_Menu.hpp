// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <filesystem>

/// The entry of the launcher in the Start menu. It is only there if the user turns it on.
namespace engine::launcher
{

    bool has_start_menu ();

    /// With `on`, a copy of the launcher in `local`/Launcher and a shortcut to it: the one that
    /// was downloaded can be moved or deleted. Without, neither. False if it could not be done.
    bool set_start_menu (bool on, const std::filesystem::path & program, const std::filesystem::path & local);

}
