// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "editor/View_Area.hpp"
#include "ui/Ui_Layout.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace engine
{

    /// A screen to preview the interface of the game on.
    struct Device
    {
        const char * name;
        int          width, height;             // of its screen, in pixels; 0: the one of the panel
        Ui_Margins   safe;                      // what a notch and the bars cover, as it is listed
    };

    /// The first one follows the window of the scene, and the last one has the size that the user writes.
    inline constexpr Device devices[] =
    {
        { "Free",             0,    0,    {}                         },
        { "Full HD",          1920, 1080, {}                         },
        { "4K",               3840, 2160, {}                         },
        { "16:10",            2560, 1600, {}                         },
        { "21:9",             2560, 1080, {}                         },
        { "4:3",              1440, 1080, {}                         },
        { "Phone",            1080, 2400, {}                         },
        { "Phone with notch", 1170, 2532, { 0.f, 141.f, 0.f, 102.f } },
        { "Tablet",           1536, 2048, {}                         },
        { "Own size",         0,    0,    {}                         },
    };

    struct Device_Choice
    {
        int        device = 0;                  // in `devices`
        bool       turned = false;              // on its side
        glm::ivec2 own    { 1280, 720 };

        void choose (std::string_view name)
        {
            for (int i = 0; i < int(std::size(devices)); ++i) if (name == devices[i].name) device = i;
        }

        bool is_own () const { return device == int(std::size(devices)) - 1; }

        /// In pixels; (0, 0) for the one that follows the window.
        glm::ivec2 size () const
        {
            glm::ivec2 result = is_own () ? glm::clamp (own, glm::ivec2(64), glm::ivec2(4096)) : glm::ivec2(devices[device].width, devices[device].height);

            if (turned) std::swap (result.x, result.y);
            return result;
        }

        Ui_Margins safe () const
        {
            const Ui_Margins & margins = devices[device].safe;

            // A quarter turn: the top is at the left.
            return turned ? Ui_Margins{ margins.top, margins.right, margins.bottom, margins.left } : margins;
        }
    };

    /// The picture of a screen of `screen` pixels inside a room of a panel, as large as it fits, in
    /// whole pixels and in the middle.
    inline View_Area fit_device (const glm::vec2 & position, const glm::vec2 & room, const glm::vec2 & screen)
    {
        const float factor = std::min (room.x / screen.x, room.y / screen.y);

        View_Area area;
        area.size     = glm::max (glm::floor (screen * factor), glm::vec2(1.f));
        area.position = position + glm::floor ((room - area.size) * 0.5f);
        area.pixels   = screen.x / area.size.x;
        return area;
    }

}
