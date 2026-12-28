// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "core/Version.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// What the launcher knows and does, without its window.
namespace engine::launcher
{

    constexpr const char * asset_name       = "Genesis_Engine-windows-x64.zip";
    constexpr std::uint64_t most_asset_size = 500ull * 1024 * 1024;

    struct Release
    {
        Version       version;
        std::string   date;                                 // "2027-01-04T10:00:00Z"
        std::string   notes;                                // Markdown
        std::string   page;                                 // on GitHub
        std::string   url;                                  // of the zip; empty if it is not usable
        std::string   digest;                               // SHA-256, 64 small hex letters
        std::uint64_t size         = 0;
        bool          is_preview   = false;
        bool          is_usable    = false;                 // it can be installed
        bool          has_launcher = false;
    };

    /// From the answer of the GitHub API, the newest first. Nothing if it is not one. With `local` the
    /// address of a file is its name, in the folder of the answer.
    std::optional< std::vector< Release > > read_releases (const std::string & text, bool local = false);

    /// The newest that can be installed, or nullptr.
    const Release * find_newest (std::span< const Release > releases, bool previews);

    /// The newest release that brings a launcher newer than this one, or nullptr. It is only said:
    /// the launcher never replaces itself.
    const Release * find_newer_launcher (std::span< const Release > releases, const Version & current, bool previews);

    struct Note
    {
        enum class Kind { title, point, text };

        Kind        kind;
        std::string text;
    };

    /// Markdown to titles, points and text, without links or the "Full Changelog".
    std::vector< Note > read_notes (std::string_view markdown);

}
