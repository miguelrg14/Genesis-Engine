// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Finds .NET and starts it through hostfxr, without nethost: its library does not link with /MTd.

#include "Cs_State.hpp"

#include "core/Log.hpp"
#include "core/Platform.hpp"

#include <coreclr_delegates.h>
#include <hostfxr.h>

#include <windows.h>

#include <array>
#include <charconv>
#include <memory>
#include <stdexcept>

namespace engine
{

    namespace fs = std::filesystem;

    namespace
    {

        /// { major, minor, patch, 0 for a preview and 1 for a release }. Nothing if it is not a version.
        std::optional< std::array< int, 4 > > read_version (const std::string & text)
        {
            std::array< int, 4 > version { 0, 0, 0, 1 };

            const char * from = text.data (), * const end = from + text.size ();

            for (int part = 0; part < 3; ++part)
            {
                const auto read = std::from_chars (from, end, version[std::size_t(part)]);
                if (read.ec != std::errc{}) return std::nullopt;

                from = read.ptr;

                if (part < 2 && (from == end || *from++ != '.')) return std::nullopt;
            }

            if (from != end) version[3] = 0;

            return version;
        }

        std::wstring read_variable (const wchar_t * name)
        {
            std::wstring value(32768, L'\0');
            value.resize (GetEnvironmentVariableW (name, value.data (), DWORD(value.size ())));
            return value;
        }

        std::string hostfxr_says;

        void HOSTFXR_CALLTYPE keep_error (const char_t * message)
        {
            hostfxr_says += platform::to_utf8 (fs::path(message)) + " ";
        }

    }

    fs::path find_highest_version (const fs::path & folder, int major)
    {
        std::optional< std::array< int, 4 > > highest;
        fs::path                              found;
        std::error_code                       error;

        for (fs::directory_iterator each (folder, error), end; !error && each != end; each.increment (error))
        {
            const auto version = each->is_directory () ? read_version (platform::to_utf8 (each->path ().filename ())) : std::nullopt;

            if (!version || (major && (*version)[0] != major) || (highest && *version <= *highest)) continue;

            highest = version;
            found   = each->path ();
        }

        return found;
    }

    fs::path find_dotnet_root ()
    {
        const auto is_dotnet = [] (const fs::path & folder) { return !find_highest_version (folder / "host/fxr").empty (); };

        if (const std::wstring given = read_variable (L"DOTNET_ROOT"); !given.empty ()) return is_dotnet (given) ? fs::path(given) : fs::path{};

        wchar_t installed[MAX_PATH] {};
        DWORD   size = sizeof(installed);

        if (RegGetValueW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\dotnet\\Setup\\InstalledVersions\\x64", L"InstallLocation",
                          RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, nullptr, installed, &size) == ERROR_SUCCESS && is_dotnet (installed)) return installed;

        const std::wstring programs = read_variable (L"ProgramFiles");

        return !programs.empty () && is_dotnet (fs::path(programs) / "dotnet") ? fs::path(programs) / "dotnet" : fs::path{};
    }

    const Cs_Api & start_dotnet (const fs::path & root, const fs::path & scripting)
    {
        static Cs_Api                api {};
        static std::string           failure;
        static bool                  started = false;
        static std::vector< void * > table;

        if (started)          return api;
        if (!failure.empty ()) throw std::runtime_error (failure);     // .NET cannot be started twice

        const auto stop = [] (const std::string & reason)
        {
            failure = "C#: " + reason + (hostfxr_says.empty () ? "" : " (" + hostfxr_says + ")");
            throw std::runtime_error (failure);
        };

        const fs::path library = find_highest_version (root / "host/fxr") / "hostfxr.dll";
        const HMODULE  module  = LoadLibraryW (library.c_str ());                  // never freed

        if (!module) stop ("cannot load " + platform::to_utf8 (library));

        const auto initialize = reinterpret_cast< hostfxr_initialize_for_runtime_config_fn >(reinterpret_cast< void * >(GetProcAddress (module, "hostfxr_initialize_for_runtime_config")));
        const auto get        = reinterpret_cast< hostfxr_get_runtime_delegate_fn          >(reinterpret_cast< void * >(GetProcAddress (module, "hostfxr_get_runtime_delegate")));
        const auto close      = reinterpret_cast< hostfxr_close_fn                         >(reinterpret_cast< void * >(GetProcAddress (module, "hostfxr_close")));
        const auto set_writer = reinterpret_cast< hostfxr_set_error_writer_fn              >(reinterpret_cast< void * >(GetProcAddress (module, "hostfxr_set_error_writer")));

        if (!initialize || !get || !close || !set_writer) stop ("this hostfxr.dll is too old");

        set_writer (&keep_error);

        const fs::path config = fs::path(scripting).replace_extension (".runtimeconfig.json");
        const fs::path host   = platform::get_executable ();

        const hostfxr_initialize_parameters parameters { sizeof(parameters), host.c_str (), root.c_str () };

        hostfxr_handle handle = nullptr;
        const int      status = initialize (config.c_str (), &parameters, &handle);

        if (status < 0 || !handle) { if (handle) close (handle); stop ("the .NET runtime did not start"); }

        void * found = nullptr;
        const int got = get (handle, hdt_load_assembly_and_get_function_pointer, &found);
        close (handle);

        if (got != 0 || !found) stop ("the .NET runtime did not start");

        const auto load = reinterpret_cast< load_assembly_and_get_function_pointer_fn >(found);

        const auto method = [&] (const wchar_t * name, auto & function)
        {
            void * pointer = nullptr;

            if (load (scripting.c_str (), L"Genesis.Host, Genesis.Scripting", name, UNMANAGEDCALLERSONLY_METHOD, nullptr, &pointer) != 0 || !pointer)
            {
                stop ("csharp/Genesis.Scripting.dll is from another version of the engine");
            }

            function = reinterpret_cast< std::remove_reference_t< decltype(function) > >(pointer);
        };

        method (L"Init",      api.init);
        method (L"Load",      api.load);
        method (L"Unload",    api.unload);
        method (L"Create",    api.create);
        method (L"Release",   api.release);
        method (L"Call",      api.call);
        method (L"Send",      api.send);
        method (L"Heard",     api.heard);
        method (L"Reset",     api.reset);
        method (L"Tick",      api.tick);
        method (L"Get_Field", api.get_field);
        method (L"Set_Field", api.set_field);

        table = make_native_table ();

        if (api.init (table.data (), int(table.size () * sizeof(void *))) != 1) stop ("csharp/Genesis.Scripting.dll is from another version of the engine");

        started = true;
        return api;
    }

}
