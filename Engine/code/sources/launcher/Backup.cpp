// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Backup.hpp"

#include "core/Platform.hpp"
#include "core/Project.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <format>
#include <functional>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace engine::launcher
{

    fs::path make_backup (const fs::path & project, const fs::path & backups)
    {
        const fs::path whole = fs::absolute (project).lexically_normal ();

        // Two games can have the same name: the start of each copy also tells their folders apart.
        const fs::path    named = whole.has_filename () ? whole.filename () : whole.parent_path ().filename ();
        const std::size_t mark  = std::hash< std::string >{} (platform::to_utf8 (whole.has_filename () ? whole : whole.parent_path ()));

        const std::string start = platform::to_utf8 (named) + std::format ("-{:08x}-", std::uint32_t(mark));

        const auto now = std::chrono::floor< std::chrono::milliseconds >(std::chrono::system_clock::now ());

        fs::path copy = backups / platform::from_utf8 (start + std::format ("{:%Y%m%d-%H%M%S}", now));

        // In the same millisecond, one more.
        for (int i = 2; fs::exists (copy); ++i) copy = backups / platform::from_utf8 (start + std::format ("{:%Y%m%d-%H%M%S}-{:03}", now, i));

        fs::create_directories (copy);
        fs::copy_file (project / Project::file_name, copy / Project::file_name);

        std::error_code error;

        for (fs::recursive_directory_iterator each (project / "assets", error), end; !error && each != end; each.increment (error))
        {
            const std::string extension = platform::to_utf8 (each->path ().extension ());

            if (!each->is_regular_file () || (extension != ".json" && extension != ".lua" && extension != ".cs" && extension != ".vert" && extension != ".frag")) continue;

            const fs::path to = copy / each->path ().lexically_relative (project);

            fs::create_directories (to.parent_path ());
            fs::copy_file (each->path (), to);
        }

        // The names end with the date, so their order is the one of time.
        std::vector< fs::path > copies;

        for (const fs::directory_entry & entry : fs::directory_iterator (backups))
        {
            if (entry.is_directory () && platform::to_utf8 (entry.path ().filename ()).starts_with (start)) copies.push_back (entry.path ());
        }

        std::ranges::sort (copies);

        while (copies.size () > most_backups)
        {
            fs::remove_all (copies.front (), error);
            copies.erase (copies.begin ());
        }

        return copy;
    }

}
