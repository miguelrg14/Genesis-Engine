// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace engine::launcher
{

    constexpr std::size_t most_backups = 5;

    /// Copies what an engine rewrites when saving: project.json and every .json, .lua, .vert and .frag of
    /// the assets. Not textures or models. Leaves only the last ones of that project. Returns where.
    /// Throws if it cannot be written.
    std::filesystem::path make_backup (const std::filesystem::path & project, const std::filesystem::path & backups);

}
