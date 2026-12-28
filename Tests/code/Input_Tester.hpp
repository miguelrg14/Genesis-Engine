// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <core/Input.hpp>

namespace engine
{

    /// Presses keys without a window.
    struct Input_Tester
    {
        static void next (Input & input, const glm::ivec2 & mouse, bool down)
        {
            input.begin_frame ();
            input.mouse_position = mouse;
            input.mouse_current  = down ? Uint32(SDL_BUTTON_LMASK) : 0;
        }

        static void wheel (Input & input, float steps) { input.mouse_wheel = steps; }

        static void next_key (Input & input, Key key)
        {
            input.begin_frame ();
            input.keys_current.fill (false);
            if (key != SDL_SCANCODE_UNKNOWN) input.keys_current[key] = true;
        }
    };

}
