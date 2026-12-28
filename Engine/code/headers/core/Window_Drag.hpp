// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <SDL.h>
#include <cstdint>
#include <exception>
#include <functional>

namespace engine
{

    /// Keeps a window drawing while its border or its title bar is dragged. Windows holds the program in
    /// a loop of its own until the mouse is let go, inside SDL_PollEvent, and meanwhile it stretches the
    /// last image. This one asks for frames from inside that loop.
    class Window_Drag
    {
        SDL_Window            * window;
        std::function< void () > draw;
        std::exception_ptr      failure;
        std::uintptr_t          timer      = 0;         // only while something is dragged
        bool                    is_drawing = false;

    public:

        /// `draw` makes one whole frame, without reading events.
        Window_Drag (SDL_Window * given_window, std::function< void () > given_draw);
       ~Window_Drag ();

        Window_Drag (const Window_Drag & ) = delete;
        Window_Drag & operator = (const Window_Drag & ) = delete;

        /// After reading the events. Throws what a frame has thrown: it cannot cross the loop of Windows.
        void finish ();

        /// From the timer of Windows.
        void draw_frame ();

    private:

        static int SDLCALL watch (void * self, SDL_Event * event);
    };

}
