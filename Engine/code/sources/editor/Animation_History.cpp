// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Animation_History.hpp"

#include "core/Platform.hpp"
#include "resources/Asset_Paths.hpp"
#include "resources/Resource_Manager.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace engine
{

    void adopt_animations (const Resource_Manager & resources, std::span< Animation_Texts * const > steps)
    {
        for (const std::string & path : resources.animation_names ())
        {
            const std::string text = resources.loaded_animation_text (path);

            if (text.empty ()) continue;

            for (Animation_Texts * step : steps) step->try_emplace (path, text);
        }
    }

    void reload_animations (Resource_Manager & resources, Animation_Texts & saved, std::span< Animation_Texts * const > steps)
    {
        for (const auto & [path, kept] : resources.reload_animations ())
        {
            const std::string text = resources.loaded_animation_text (path);

            if      (kept)          { if (!text.empty ()) saved[path] = text; }
            else if (text.empty ()) for (Animation_Texts * step : steps) step->erase (path);             // broken now
            else                    for (Animation_Texts * step : steps) (*step)[path] = text;
        }
    }

    void create_animation (Resource_Manager & resources, const std::string & path, const std::string & model_path)
    {
        const std::filesystem::path file = platform::from_utf8 (resources.get_root () + path);
        std::error_code             error;

        if (std::filesystem::exists (file, error)) throw std::runtime_error ("there is already a file " + path);

        const auto model = resources.model (model_path);

        if (model->clips.empty ()) throw std::runtime_error (model_path + " has no clips");

        std::filesystem::create_directories (file.parent_path (), error);

        std::ofstream output (file, std::ios::binary);
        output << to_text (make_graph (model_path, *model));
        output.close ();

        if (!output) throw std::runtime_error ("cannot write " + path);
    }

    void move_animations (Animation_Texts & texts, const std::string & from, const std::string & to, bool is_folder)
    {
        Animation_Texts moved;

        for (auto & [path, text] : texts) moved[follow_move (path, from, to)] = change_paths (std::move(text), from, to, is_folder);

        texts = std::move(moved);
    }

}
