// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <scripting/Cs_Tools.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>

int main (int count, char * arguments[])
{
    // Genesis_Engine_Tests.exe --write-bindings <Scripting folder>: after changing the table of Cs_Table.cpp.
    if (count == 3 && std::strcmp (arguments[1], "--write-bindings") == 0)
    {
        const auto write = [folder = std::filesystem::path(arguments[2])] (const char * name, const std::string & text)
        {
            std::ofstream file(folder / "Generated" / name, std::ios::binary);
            file << text;
            file.close ();
            return bool(file);
        };

        const bool good = write ("Native.g.cs", engine::write_native_bindings ()) && write ("Components.g.cs", engine::write_component_bindings ());

        std::printf (good ? "written\n" : "cannot write them\n");
        return good ? 0 : 1;
    }

    int failures = 0, skipped = 0;

    const auto start = std::chrono::steady_clock::now ();

    for (const tests::Test_Case & test : tests::all_tests ())
    {
        try
        {
            test.function ();
            std::printf ("[  OK  ] %s\n", test.name);
        }
        catch (const tests::Check_Failure & failure)
        {
            ++failures;
            std::printf ("[ FAIL ] %s\n         %s\n", test.name, failure.message.c_str ());
        }
        catch (const tests::Skip & skip)
        {
            std::size_t length = 0;
            getenv_s (&length, nullptr, 0, "GENESIS_NEEDS_DOTNET");

            const bool needed = length > 0;

            ++(needed ? failures : skipped);
            std::printf ("[ %s ] %s\n         %s\n", needed ? "FAIL" : "SKIP", test.name, skip.reason.c_str ());
        }
        catch (const std::exception & exception)
        {
            ++failures;
            std::printf ("[ FAIL ] %s\n         exception: %s\n", test.name, exception.what ());
        }
    }

    const double milliseconds = std::chrono::duration< double, std::milli >(std::chrono::steady_clock::now () - start).count ();

    std::printf
    (
        "\n%zu tests, %d failed, %d skipped (%.1f ms)\n",
        tests::all_tests ().size (), failures, skipped, milliseconds
    );

    return failures;
}
