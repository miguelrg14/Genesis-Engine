// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace engine::launcher
{

    struct Known_Project
    {
        std::string  folder;                                // absolute, UTF-8, with '/'
        std::int64_t opened = 0;                            // seconds since 1970, by the launcher
        std::int64_t hidden = 0;                            // when it was taken off the list
        std::string  version;                               // the engine of "Open with"
        std::string  accepted;                              // see Open_Choice
    };

    /// What a project says of itself. Reading it can take long with a network folder: from a worker.
    struct Project_Info
    {
        std::string           folder;
        std::string           name;
        std::string           made_with;
        std::filesystem::path picture;                      // empty if it has none
        std::int64_t          opened  = 0;                  // the later of the launcher and the editor
        bool                  exists  = false;
    };

    /// `projects.json`.
    struct Project_List
    {
        std::vector< Known_Project > all;

        std::string to_text () const;

        /// What is wrong is left out.
        static Project_List from_text (const std::string & text);

        /// The one of that folder, written in any way; it is added if it is not there.
        Known_Project & find_or_add (const std::filesystem::path & folder);

        /// The ones that the editor opened, from its preferences. Hidden ones stay hidden.
        void merge_recent (const std::vector< std::string > & recent);
    };

    Project_Info read_project_info (const Known_Project & known);

    /// Off the list until it is opened again after that.
    bool is_hidden (const Known_Project & known, const Project_Info & info);

    void sort_projects (std::vector< Project_Info > & projects, bool by_name);

    /// In its name or its folder, with any case.
    bool matches (const Project_Info & project, std::string_view text);

}
