// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>
#include <core/Window.hpp>
#include <core/Window_Drag.hpp>

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <glad/glad.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <SDL_syswm.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>

namespace
{

    namespace fs = std::filesystem;

    /// SDL2.dll travels inside the program: it is written in the folder of the user when it is missing or
    /// different, and loaded from there by its whole path. Nothing of SDL may be called before.
    bool load_sdl ()
    {
        const HRSRC found = FindResourceW (nullptr, L"SDL2_DLL", reinterpret_cast< LPCWSTR >(RT_RCDATA));

        if (!found) return false;

        const char * const data = static_cast< const char * >(LockResource (LoadResource (nullptr, found)));
        const std::size_t  size = SizeofResource (nullptr, found);

        const fs::path folder = engine::platform::get_local_folder () / "Launcher" / ("SDL2-" SDL_VERSION_TEXT);
        const fs::path file   = folder / "SDL2.dll";

        const auto is_the_same = [&]
        {
            std::ifstream in (file, std::ios::binary);
            const std::string kept { std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >() };

            return kept.size () == size && std::memcmp (kept.data (), data, size) == 0;
        };

        if (!is_the_same ())
        {
            std::error_code error;
            fs::create_directories (folder, error);

            fs::path written = file;
            written += ".tmp";

            {
                std::ofstream out (written, std::ios::binary | std::ios::trunc);
                out.write (data, std::streamsize(size));
            }

            fs::rename (written, file, error);

            if (!is_the_same ()) return false;
        }

        return LoadLibraryExW (file.c_str (), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) != nullptr;
    }

    BOOL CALLBACK bring_to_front (HWND window, LPARAM name)
    {
        if (!GetPropW (window, reinterpret_cast< const wchar_t * >(name))) return TRUE;

        if (IsIconic (window)) ShowWindow (window, SW_RESTORE);
        SetForegroundWindow (window);

        return FALSE;
    }

    void run (const fs::path & releases, const std::wstring & mark)
    {
        engine::Window window ({ .title = "Genesis Launcher", .width = 1280, .height = 800, .resizable = true, .vsync = true, .depth_bits = 0, .stencil_bits = 0 });

        IMGUI_CHECKVERSION ();
        ImGui::CreateContext ();

        ImGuiIO & io = ImGui::GetIO ();
        io.IniFilename  = nullptr;                          // nothing to remember
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        ImGui_ImplSDL2_InitForOpenGL (window.get_handle (), window.get_context ());
        ImGui_ImplOpenGL3_Init       ("#version 330 core");

        SDL_EventState (SDL_DROPFILE, SDL_ENABLE);

        {
            launcher_app::Launcher_App app (releases);

            SDL_SetWindowMinimumSize (window.get_handle (), int(900.f * window.get_screen_scale ()), int(560.f * window.get_screen_scale ()));

            // A second launcher finds this window by its mark.
            SDL_SysWMinfo info;
            SDL_VERSION (&info.version);
            if (SDL_GetWindowWMInfo (window.get_handle (), &info)) SetPropW (info.info.win.window, mark.c_str (), reinterpret_cast< HANDLE >(1));

            const auto draw = [&]
            {
                int width = 0, height = 0;
                SDL_GL_GetDrawableSize (window.get_handle (), &width, &height);

                ImGui_ImplOpenGL3_NewFrame ();
                ImGui_ImplSDL2_NewFrame    ();
                ImGui::NewFrame            ();

                app.draw (window.get_screen_scale ());

                ImGui::Render ();

                glViewport   (0, 0, width, height);
                glClearColor (0.f, 0.f, 0.f, 1.f);
                glClear      (GL_COLOR_BUFFER_BIT);

                ImGui_ImplOpenGL3_RenderDrawData (ImGui::GetDrawData ());
                window.swap_buffers ();
            };

            engine::Window_Drag drag (window.get_handle (), draw);

            bool running = true, had_focus = true;
            int  frames  = 4;                               // ImGui needs some after what happens

            while (running)
            {
                const Uint32 flags   = SDL_GetWindowFlags (window.get_handle ());
                const bool   focused = (flags & SDL_WINDOW_INPUT_FOCUS) != 0;
                const bool   hidden  = (flags & SDL_WINDOW_MINIMIZED)   != 0;
                const bool   moving  = focused && !hidden && !app.style.less_motion;

                // Without focus or a task it sleeps: at rest it does not use the graphics card.
                const int wait = frames > 0 ? 0 : moving || app.install_state.running ? 33 : app.notice.empty () ? -1 : 500;

                SDL_Event event;

                for (int got = wait < 0 ? SDL_WaitEvent (&event) : SDL_WaitEventTimeout (&event, wait); got; got = SDL_PollEvent (&event))
                {
                    ImGui_ImplSDL2_ProcessEvent (&event);
                    frames = 3;

                    if (event.type == SDL_QUIT) running = false;

                    if (event.type == SDL_DROPFILE)
                    {
                        app.add_folder (engine::platform::from_utf8 (event.drop.file));
                        SDL_free (event.drop.file);
                    }

                    if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) window.on_resize (unsigned(event.window.data1), unsigned(event.window.data2));
                }

                drag.finish ();

                // Coming back: the editor may have changed the projects.
                const bool has_focus = (SDL_GetWindowFlags (window.get_handle ()) & SDL_WINDOW_INPUT_FOCUS) != 0;

                if (has_focus && !had_focus) { app.refresh_engines (); app.scan_projects (); }
                had_focus = has_focus;

                if (frames > 0) --frames;

                if (SDL_GetWindowFlags (window.get_handle ()) & SDL_WINDOW_MINIMIZED)
                {
                    frames = 0;
                    app.take_results ();
                    SDL_Delay (100);
                    continue;
                }

                draw ();

                // Vsync may be off in the driver: never more often than it is needed.
                SDL_Delay (10);

                if (std::exchange (app.wants_minimize, false)) SDL_MinimizeWindow (window.get_handle ());
            }
        }

        ImGui_ImplOpenGL3_Shutdown ();
        ImGui_ImplSDL2_Shutdown    ();
        ImGui::DestroyContext      ();
    }

}

int WINAPI wWinMain (HINSTANCE, HINSTANCE, PWSTR, int)
{
    // A program that is in Downloads takes no library from there.
    SetDefaultDllDirectories (LOAD_LIBRARY_SEARCH_SYSTEM32);

    fs::path releases;                                      // --releases <folder>, to try without publishing

    int count = 0;

    if (wchar_t ** const arguments = CommandLineToArgvW (GetCommandLineW (), &count))
    {
        for (int i = 1; i + 1 < count; ++i) if (std::wstring_view(arguments[i]) == L"--releases") releases = fs::absolute (arguments[i + 1]);
        LocalFree (arguments);
    }

    // One for each folder of the user: the second brings the first to the front and ends.
    const std::wstring name = L"Local\\GenesisLauncher-" + std::to_wstring (std::hash< std::wstring >{} (engine::platform::get_user_folder ().wstring ()));

    const HANDLE only = CreateMutexW (nullptr, FALSE, name.c_str ());

    if (only && GetLastError () == ERROR_ALREADY_EXISTS)
    {
        EnumWindows (bring_to_front, reinterpret_cast< LPARAM >(name.c_str ()));
        return 0;
    }

    try
    {
        if (!load_sdl ()) throw std::runtime_error ("SDL2 could not be written in your folder.");

        SDL_SetMainReady ();
        run (releases, name);
    }
    catch (const std::exception & exception)
    {
        MessageBoxA (nullptr, exception.what (), "Genesis Launcher", MB_ICONERROR);
        return 1;
    }

    return 0;
}
