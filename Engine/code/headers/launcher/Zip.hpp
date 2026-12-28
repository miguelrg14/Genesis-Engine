// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace engine::launcher
{

    /// The user stopped what was being done.
    struct Cancelled {};

    /// A file that was written, to check it later.
    struct File_Info
    {
        std::string   name;                                 // inside its folder, with '/', UTF-8
        std::uint64_t size = 0;
        std::uint32_t crc  = 0;
    };

    struct Zip_Entry
    {
        std::string   name;                                 // with '/'; a folder ends with one
        std::uint64_t offset = 0;                           // of its bytes in the zip
        std::uint64_t packed = 0;
        std::uint64_t size   = 0;
        std::uint32_t crc    = 0;
        bool          is_deflated = false;

        bool is_folder () const { return !name.empty () && name.back () == '/'; }
    };

    struct Zip_Limits
    {
        std::size_t   files = 10000;
        std::uint64_t bytes = 2ull * 1024 * 1024 * 1024;    // unpacked, all together
    };

    /// Why that name cannot be written in a folder, or empty if it can.
    std::string find_name_problem (std::string_view name);

    /// The list at the end of a zip. Throws if it is cut, has a link, a name that find_name_problem
    /// refuses or repeats, goes over the limits, or does not hang from one folder.
    std::vector< Zip_Entry > read_entries (std::span< const std::uint8_t > zip, const Zip_Limits & limits = {});

    std::uint32_t compute_crc32 (std::span< const std::uint8_t > bytes, std::uint32_t before = 0);

    /// Writes what is inside the top folder of the zip into `folder`, which must be empty. Nothing is
    /// written if read_entries throws. Throws Cancelled, or an exception on a wrong size or CRC.
    std::vector< File_Info > extract (std::span< const std::uint8_t > zip, const std::filesystem::path & folder,
                                      const std::function< void (std::uint64_t done, std::uint64_t total) > & progress = {}, std::stop_token stop = {});

}
