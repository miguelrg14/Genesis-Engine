// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Runs the compiler of the .NET SDK, csc.dll, without dotnet build: no restore, no packages, no network.
// shortcut: a process for each compilation, about half a second; Roslyn inside the process if that bothers.

#include "Cs_State.hpp"

#include "core/Platform.hpp"

#include <windows.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <sstream>

namespace engine
{

    namespace fs = std::filesystem;

    namespace
    {

        std::string read_text (const fs::path & file)
        {
            std::ifstream      stream(file, std::ios::binary);
            std::ostringstream text;

            text << stream.rdbuf ();
            return text.str ();
        }

        /// Starts a program and waits for it, with what it writes in `output`. Only that file is inherited: the
        /// compiler server that stays behind must not hold the pipes of whoever runs the engine.
        bool run (const fs::path & program, const std::vector< std::string > & arguments, const fs::path & folder, const fs::path & output)
        {
            SECURITY_ATTRIBUTES inherited { sizeof(inherited), nullptr, TRUE };

            HANDLE file = CreateFileW (output.c_str (), GENERIC_WRITE, FILE_SHARE_READ, &inherited, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;

            SIZE_T size = 0;
            InitializeProcThreadAttributeList (nullptr, 1, 0, &size);

            std::vector< std::byte > memory(size);

            STARTUPINFOEXW startup {};
            startup.StartupInfo.cb         = sizeof(startup);
            startup.StartupInfo.dwFlags    = STARTF_USESTDHANDLES;
            startup.StartupInfo.hStdOutput = file;
            startup.StartupInfo.hStdError  = file;
            startup.lpAttributeList        = reinterpret_cast< LPPROC_THREAD_ATTRIBUTE_LIST >(memory.data ());

            InitializeProcThreadAttributeList (startup.lpAttributeList, 1, 0, &size);
            UpdateProcThreadAttribute (startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &file, sizeof(file), nullptr, nullptr);

            std::wstring        line = platform::make_command_line (program, arguments);
            PROCESS_INFORMATION process {};

            const BOOL launched = CreateProcessW (program.c_str (), line.data (), nullptr, nullptr, TRUE,
                                                  CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, folder.c_str (), &startup.StartupInfo, &process);

            DeleteProcThreadAttributeList (startup.lpAttributeList);
            CloseHandle (file);

            if (!launched) return false;

            // Two minutes: longer means that it hangs.
            if (WaitForSingleObject (process.hProcess, 120000) != WAIT_OBJECT_0) TerminateProcess (process.hProcess, 1);

            DWORD code = 1;
            GetExitCodeProcess (process.hProcess, &code);

            CloseHandle (process.hThread);
            CloseHandle (process.hProcess);

            return code == 0;
        }

        std::string quoted (const fs::path & path) { return "\"" + platform::to_utf8 (path) + "\""; }

    }

    std::optional< Compiler_Message > read_compiler_message (std::string_view line, std::string_view assets)
    {
        // "C:\game\assets\scripts\Door.cs(12,5): error CS0103: text". The words can be in any language.
        while (!line.empty () && (line.back () == '\r' || line.back () == '\n')) line.remove_suffix (1);

        std::size_t kind = line.find ("error CS");
        const bool  is_error = kind != std::string_view::npos;

        if (!is_error) kind = line.find ("warning CS");
        if (kind == std::string_view::npos) return std::nullopt;

        const std::size_t code  = line.find ("CS", kind);
        const std::size_t colon = line.find (':', code);
        if (colon == std::string_view::npos) return std::nullopt;

        Compiler_Message message;
        message.is_error = is_error;

        std::string_view text = line.substr (colon + 1);
        while (text.starts_with (' ')) text.remove_prefix (1);

        const std::string number(line.substr (code, colon - code));
        const std::size_t place = line.rfind ("): ", kind);
        const std::size_t open  = place == std::string_view::npos ? place : line.rfind ('(', place);

        if (open == std::string_view::npos)
        {
            message.text = "C#: " + std::string(text) + " (" + number + ")";
            return message;
        }

        int at = 0;
        std::from_chars (line.data () + open + 1, line.data () + place, at);

        std::string file(line.substr (0, open));
        std::ranges::replace (file, '\\', '/');

        const auto lower = [] (char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };

        if (file.size () > assets.size () && std::ranges::equal (std::string_view(file).substr (0, assets.size ()), assets, {}, lower, lower))
        {
            file.erase (0, assets.size ());
        }

        message.file = file;
        message.text = file + ":" + std::to_string (at) + ": " + std::string(text) + " (" + number + ")";
        return message;
    }

    Cs_Build compile_scripts (const fs::path & dotnet, const fs::path & project, const fs::path & scripting,
                              const std::vector< fs::path > & sources, const std::string & assets)
    {
        const fs::path work = project / ".genesis/csharp";
        const fs::path dll  = work / "bin/Scripts.dll";

        const auto failure = [] (const std::string & text) { return Cs_Build{ false, { { true, {}, text } } }; };

        std::error_code error;
        fs::create_directories (work / "bin", error);

        // Nothing to do if nothing changed: not even the SDK is needed then.
        std::string key = "1";

        const auto note = [&key, &error] (const fs::path & file)
        {
            key += platform::to_utf8 (file) + "|" + std::to_string (fs::file_size (file, error)) + "|"
                 + std::to_string (fs::last_write_time (file, error).time_since_epoch ().count ()) + "\n";
        };

        for (const fs::path & source : sources) note (source);
        note (scripting);

        const fs::path record = work / "build.txt";

        if (read_text (record) == key && fs::exists (dll, error)) return { true, {} };

        fs::remove (record, error);

        const fs::path sdk = find_highest_version (dotnet / "sdk");
        const fs::path csc = sdk / "Roslyn/bincore/csc.dll";

        if (sdk.empty () || !fs::exists (csc, error)) return failure ("The scripts in C# cannot be compiled: the .NET SDK is missing.");

        std::string arguments = "-nologo -target:library -nostdlib -deterministic -fullpaths -preferreduilang:en -debug:portable -optimize-\n"
                                "-define:GENESIS;GENESIS_EDITOR -nowarn:0649,0169,0414\n"
                                "-out:\".genesis/csharp/bin/Scripts.dll\"\n";

        // The reference pack of the SDK, or the libraries of the runtime where there is none.
        const fs::path pack = find_highest_version (dotnet / "packs/Microsoft.NETCore.App.Ref", 10) / "ref/net10.0";
        const bool     has_pack   = fs::exists (pack, error);
        const fs::path references = has_pack ? pack : find_highest_version (dotnet / "shared/Microsoft.NETCore.App");

        for (fs::directory_iterator each (references, error), end; !error && each != end; each.increment (error))
        {
            const std::string name = platform::to_utf8 (each->path ().filename ());

            const bool wanted = name.ends_with (".dll") && (has_pack || name == "mscorlib.dll" || name == "netstandard.dll" || name == "Microsoft.CSharp.dll"
                                || (name.starts_with ("System") && name.find ("Native") == std::string::npos));

            if (wanted) arguments += "-r:" + quoted (each->path ()) + "\n";
        }

        arguments += "-r:" + quoted (scripting) + "\n";

        for (const fs::path & source : sources) arguments += quoted (source) + "\n";

        std::ofstream (work / "scripts.rsp", std::ios::binary) << arguments;

        const fs::path output = work / "csc.txt";

        const bool good = run (dotnet / "dotnet.exe", { "exec", platform::to_utf8 (csc), "-noconfig", "-shared", "-utf8output", "@.genesis/csharp/scripts.rsp" },
                               project, output);

        Cs_Build build { good, {} };

        const std::string said = read_text (output);

        std::istringstream lines(said);

        for (std::string line; std::getline (lines, line); )
        {
            if (auto message = read_compiler_message (line, assets)) build.messages.push_back (std::move(*message));
        }

        if (!good && std::ranges::none_of (build.messages, &Compiler_Message::is_error))
        {
            build.messages.push_back ({ true, {}, "C#: the compiler failed: " + (said.empty () ? std::string("it did not start") : said) });
        }

        if (good) std::ofstream (record, std::ios::binary) << key;

        return build;
    }

}
