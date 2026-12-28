// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "ui/Ui_Layout.hpp"

#include <span>
#include <string>
#include <string_view>

namespace engine
{

    /// Where a window of the system can be, in the desktop. The rectangle is what is under its title, which
    /// is `title` high. One whose title can be taken is not moved; the others go to the screen they are
    /// most in, or to the first one, and are reduced to fit.
    Ui_Rect fit_in_screens (const Ui_Rect & window, std::span< const Ui_Rect > work_areas, float title);

    /// The same for every window outside the main one that a layout of Dear ImGui has, before it is loaded.
    std::string fit_layout_in_screens (std::string_view layout, std::span< const Ui_Rect > work_areas, float title);

}
