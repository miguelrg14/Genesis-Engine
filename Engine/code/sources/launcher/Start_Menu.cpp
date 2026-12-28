// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Start_Menu.hpp"

#include "core/Platform.hpp"

namespace fs = std::filesystem;

namespace engine::launcher
{

    namespace
    {

        fs::path shortcut_file () { return platform::get_start_menu_folder () / "Genesis Launcher.lnk"; }

    }

    bool has_start_menu ()
    {
        std::error_code error;
        return fs::is_regular_file (shortcut_file (), error);
    }

    bool set_start_menu (bool on, const fs::path & program, const fs::path & local)
    {
        const fs::path  copy = local / "Launcher" / "Genesis_Launcher.exe";
        std::error_code error;

        if (!on)
        {
            fs::remove (shortcut_file (), error);

            const bool removed = !error;

            // A launcher that runs from the copy cannot delete it: it stays, without its entry.
            fs::remove (copy, error);

            return removed;
        }

        if (!fs::equivalent (program, copy, error))
        {
            fs::create_directories (copy.parent_path (), error);
            fs::copy_file (program, copy, fs::copy_options::overwrite_existing, error);

            if (error) return false;
        }

        fs::create_directories (shortcut_file ().parent_path (), error);

        return platform::make_shortcut (shortcut_file (), copy);
    }

}
