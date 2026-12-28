// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace engine
{

    constexpr int picture_width  = 640;
    constexpr int picture_height = 360;

    /// The BMP of the picture of a project, from an image in RGBA with the bottom row first, as
    /// OpenGL gives it. What does not fit in 16:9 is cut off at both sides. Empty without an image.
    std::vector< std::uint8_t > make_picture (std::span< const std::uint8_t > rgba, int width, int height);

}
