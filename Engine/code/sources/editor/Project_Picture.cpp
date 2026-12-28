// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Project_Picture.hpp"

#include <algorithm>
#include <cstddef>

namespace engine
{

    std::vector< std::uint8_t > make_picture (std::span< const std::uint8_t > rgba, int width, int height)
    {
        if (width <= 0 || height <= 0 || rgba.size () < std::size_t(width) * std::size_t(height) * 4) return {};

        // The biggest 16:9 in the middle of the image.
        const int taken_width  = std::max (1, std::min (width,  height * picture_width  / picture_height));
        const int taken_height = std::max (1, std::min (height, width  * picture_height / picture_width ));
        const int left         = (width  - taken_width ) / 2;
        const int bottom       = (height - taken_height) / 2;

        constexpr std::size_t header = 54, pixels = std::size_t(picture_width) * picture_height * 3;     // the rows are multiples of 4

        std::vector< std::uint8_t > file (header + pixels, 0);

        const auto put = [&file] (std::size_t at, std::uint32_t value)
        {
            for (int i = 0; i < 4; ++i) file[at + std::size_t(i)] = std::uint8_t(value >> (8 * i));
        };

        file[0] = 'B'; file[1] = 'M';
        put ( 2, std::uint32_t(file.size ()));
        put (10, std::uint32_t(header));
        put (14, 40);
        put (18, picture_width);
        put (22, picture_height);                           // positive: the bottom row first
        file[26] = 1;                                       // planes
        file[28] = 24;                                      // bits per pixel
        put (34, std::uint32_t(pixels));

        std::uint8_t * out = file.data () + header;

        for (int y = 0; y < picture_height; ++y)
        {
            const int from_y = bottom + y * taken_height / picture_height, to_y = std::max (from_y + 1, bottom + (y + 1) * taken_height / picture_height);

            for (int x = 0; x < picture_width; ++x)
            {
                const int from_x = left + x * taken_width / picture_width, to_x = std::max (from_x + 1, left + (x + 1) * taken_width / picture_width);

                // The average of the pixels that fall in this one.
                unsigned sum[3] {}, count = 0;

                for (int j = from_y; j < to_y; ++j) for (int i = from_x; i < to_x; ++i, ++count)
                {
                    const std::uint8_t * pixel = rgba.data () + (std::size_t(j) * std::size_t(width) + std::size_t(i)) * 4;

                    for (int c = 0; c < 3; ++c) sum[c] += pixel[c];
                }

                for (int c = 2; c >= 0; --c) *out++ = std::uint8_t(sum[c] / count);        // BMP: blue first
            }
        }

        return file;
    }

}
