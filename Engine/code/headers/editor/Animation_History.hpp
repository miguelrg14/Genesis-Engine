// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <map>
#include <span>
#include <string>

/// What the editor does with the animation graphs in its steps to undo. Each step keeps the text of
/// every graph that was loaded, by its path, next to the scene and the materials.
namespace engine
{

    class Resource_Manager;

    using Animation_Texts = std::map< std::string, std::string >;

    /// A graph is loaded when something first asks for it: each step that does not have it receives the
    /// text of its file. Without this, loading one would look like a change.
    void adopt_animations  (const Resource_Manager & resources, std::span< Animation_Texts * const > steps);

    /// Reads again the graphs that changed outside. It cannot be undone, so every step receives the new
    /// text; with changes that are not saved, only `saved` does, and they are still to be saved.
    void reload_animations (Resource_Manager & resources, Animation_Texts & saved, std::span< Animation_Texts * const > steps);

    /// Writes a new graph for a model, which plays its first clip. Throws std::runtime_error if there is
    /// a file with that path, the model cannot be read or has no clips, or the file cannot be written.
    void create_animation  (Resource_Manager & resources, const std::string & path, const std::string & model_path);

    /// A file or a folder of the assets has another path: the graphs of a step, and what they name.
    void move_animations   (Animation_Texts & texts, const std::string & from, const std::string & to, bool is_folder);

}
