// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "core/Window_Drag.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <SDL_syswm.h>

#include <utility>

namespace engine
{

    namespace
    {

        HWND handle_of (SDL_Window * window)
        {
            SDL_SysWMinfo info;
            SDL_VERSION (&info.version);

            return SDL_GetWindowWMInfo (window, &info) ? info.info.win.window : nullptr;
        }

        /// If this thread is inside the loop of Windows that moves and resizes.
        bool is_dragging ()
        {
            GUITHREADINFO info { .cbSize = sizeof(GUITHREADINFO) };

            return GetGUIThreadInfo (GetCurrentThreadId (), &info) && (info.flags & GUI_INMOVESIZE);
        }

        void CALLBACK on_timer (HWND, UINT, UINT_PTR drag, DWORD)
        {
            if (is_dragging ()) reinterpret_cast< Window_Drag * >(drag)->draw_frame ();
        }

    }

    Window_Drag::Window_Drag (SDL_Window * given_window, std::function< void () > given_draw)
    :
        window(given_window),
        draw  (std::move(given_draw))
    {
        SDL_AddEventWatch (&Window_Drag::watch, this);
    }

    Window_Drag::~Window_Drag ()
    {
        SDL_DelEventWatch (&Window_Drag::watch, this);

        if (timer) KillTimer (handle_of (window), timer);
    }

    int Window_Drag::watch (void * self, SDL_Event * event)
    {
        Window_Drag & drag = *static_cast< Window_Drag * >(self);

        // Other events can come from other threads.
        if (event->type != SDL_WINDOWEVENT || event->window.windowID != SDL_GetWindowID (drag.window)) return 0;

        const bool resized = event->window.event == SDL_WINDOWEVENT_SIZE_CHANGED;

        if ((!resized && event->window.event != SDL_WINDOWEVENT_MOVED) || !is_dragging ()) return 0;

        // With the mouse still there are no more events, and the game goes on.
        if (!drag.timer) drag.timer = SetTimer (handle_of (drag.window), reinterpret_cast< UINT_PTR >(self), 15, &on_timer);

        if (resized) drag.draw_frame ();

        return 0;
    }

    void Window_Drag::draw_frame ()
    {
        if (is_drawing || failure) return;

        is_drawing = true;

        try         { draw (); }
        catch (...) { failure = std::current_exception (); }

        is_drawing = false;
    }

    void Window_Drag::finish ()
    {
        if (timer) KillTimer (handle_of (window), std::exchange (timer, 0));

        if (failure) std::rethrow_exception (std::exchange (failure, nullptr));
    }

}
