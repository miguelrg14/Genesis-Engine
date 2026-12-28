// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "launcher/Releases.hpp"
#include "launcher/Zip.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <vector>

namespace engine::launcher
{

    constexpr const char * editor_name = "Genesis_Engine.exe";

    /// Why something could not be installed or removed, in words for the user.
    struct Install_Error : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    struct Installed
    {
        Version                  version;
        std::filesystem::path    folder;
        std::int64_t             date = 0;                  // seconds since 1970
        std::vector< File_Info > files;

        std::uint64_t get_size () const;
    };

    enum class Phase { downloading, checking, unpacking, finishing };

    /// Gives the bytes of the zip of a release. Throws Cancelled or Install_Error.
    using Fetch = std::function< void (const Release & , const std::function< bool (std::span< const std::uint8_t >) > & sink, std::stop_token) >;

    /// The one of GitHub.
    Fetch fetch_from_web ();

    /// The one of a folder made by tools/make_test_release.ps1.
    Fetch fetch_from_folder (std::filesystem::path folder);

    enum class Removal { removed, in_use, not_ours, failed };

    /// The engines that the launcher installs, one folder each.
    class Versions
    {
        std::filesystem::path folder;

    public:

        /// Replaced by the tests.
        std::function< std::uint64_t (const std::filesystem::path & ) > get_free_space;
        std::function< bool (const std::filesystem::path & ) >          is_in_use;
        std::function< bool (const std::filesystem::path & ) >          recycle;

        explicit Versions (std::filesystem::path given_folder);

        const std::filesystem::path & get_folder () const { return folder; }

        /// The whole ones, the newest first.
        std::vector< Installed > list () const;

        /// Downloads, checks and unpacks apart, and renames at the end: the version exists whole or not at
        /// all. Nothing is run. Throws Cancelled or Install_Error.
        void install (const Release & release, const Fetch & fetch,
                      const std::function< void (Phase , std::uint64_t done, std::uint64_t total) > & progress = {}, std::stop_token stop = {}) const;

        /// The files that are not as they were installed.
        std::vector< std::string > check_files (const Installed & installed) const;

        /// To the recycle bin, only a folder that install made and whose editor is not running.
        Removal remove (const Version & version) const;

        /// Deletes what a power cut left of an install.
        void clean_partial () const;
    };

    /// A folder with an editor that the user built.
    struct Build
    {
        std::string           name;
        std::filesystem::path folder;
    };

    /// From version.json beside it; nothing: a development build.
    std::optional< Version > read_build_version (const std::filesystem::path & folder);

    /// `launcher.json`, which the editor reads to find the launcher.
    struct Launcher_Settings
    {
        std::string          path;                          // of the launcher
        std::string          default_engine;                // for new projects
        bool                 previews = false;
        std::string          shortcut_version;              // of the copy in the Start menu
        std::vector< Build > builds;

        std::string to_text () const;

        /// What is wrong or missing keeps its default.
        static Launcher_Settings from_text (const std::string & text);
    };

    /// Writes the answer of GitHub, only if it is one: a bad one keeps the last.
    bool keep_answer (const std::filesystem::path & file, const std::string & text);

}
