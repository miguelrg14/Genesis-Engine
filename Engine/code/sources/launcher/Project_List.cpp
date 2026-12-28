// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Project_List.hpp"

#include "core/Platform.hpp"
#include "core/Project.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <system_error>

namespace fs = std::filesystem;

namespace engine::launcher
{

    namespace
    {

        using Json = nlohmann::ordered_json;

        std::string lower (std::string text)
        {
            for (char & letter : text) letter = char(std::tolower (static_cast< unsigned char >(letter)));
            return text;
        }

        /// Absolute, with '/' and without one at the end.
        std::string tidy (const fs::path & folder)
        {
            std::error_code error;
            std::string     text = platform::to_utf8 (folder);

            std::ranges::replace (text, '\\', '/');

            const fs::path whole = fs::absolute (platform::from_utf8 (text), error);

            text = platform::to_utf8 ((error ? platform::from_utf8 (text) : whole).lexically_normal ());

            while (text.size () > 3 && text.back () == '/') text.pop_back ();

            return text;
        }

        /// Seconds since 1970 of the last write, or 0.
        std::int64_t written_at (const fs::path & file)
        {
            std::error_code error;
            const auto      time = fs::last_write_time (file, error);

            if (error) return 0;

            return std::chrono::duration_cast< std::chrono::seconds >(std::chrono::clock_cast< std::chrono::system_clock >(time).time_since_epoch ()).count ();
        }

    }

    std::string Project_List::to_text () const
    {
        Json json = { { "format", 1 }, { "projects", Json::array () } };

        for (const Known_Project & project : all)
        {
            Json item = { { "folder", project.folder }, { "opened", project.opened }, { "hidden", project.hidden } };

            if (!project.version.empty ())  item["version"]  = project.version;
            if (!project.accepted.empty ()) item["accepted"] = project.accepted;

            json["projects"].push_back (std::move(item));
        }

        return json.dump (2) + "\n";
    }

    Project_List Project_List::from_text (const std::string & text)
    {
        Project_List list;

        const Json json = Json::parse (text, nullptr, false);

        if (!json.is_object () || !json.contains ("projects") || !json["projects"].is_array ()) return list;

        for (const Json & item : json["projects"])
        {
            try
            {
                Known_Project project
                {
                    .folder   = item.at ("folder").get< std::string > (),
                    .opened   = item.value ("opened",   std::int64_t(0)),
                    .hidden   = item.value ("hidden",   std::int64_t(0)),
                    .version  = item.value ("version",  ""),
                    .accepted = item.value ("accepted", ""),
                };

                if (!project.folder.empty ()) list.all.push_back (std::move(project));
            }
            catch (const Json::exception & ) {}
        }

        return list;
    }

    Known_Project & Project_List::find_or_add (const fs::path & folder)
    {
        const std::string text = tidy (folder), key = lower (text);

        for (Known_Project & project : all) if (lower (tidy (platform::from_utf8 (project.folder))) == key) return project;

        return all.emplace_back (Known_Project{ .folder = text, .version = {}, .accepted = {} });
    }

    void Project_List::merge_recent (const std::vector< std::string > & recent)
    {
        for (const std::string & folder : recent) if (!folder.empty ()) find_or_add (platform::from_utf8 (folder));
    }

    Project_Info read_project_info (const Known_Project & known)
    {
        const fs::path  folder = platform::from_utf8 (known.folder);
        std::error_code error;

        Project_Info info { .folder = known.folder, .name = platform::to_utf8 (folder.filename ()), .made_with = {}, .picture = {}, .opened = known.opened };

        info.exists = fs::is_regular_file (folder / Project::file_name, error);

        if (!info.exists) return info;

        // A project that cannot be read is still in the list, to be shown.
        try
        {
            const Project project = Project::load (folder);

            info.name      = project.name;
            info.made_with = project.engine;
        }
        catch (const std::exception & ) {}

        for (const fs::path & picture : { folder / "picture.png", folder / ".genesis/picture.bmp" })
        {
            if (info.picture.empty () && fs::is_regular_file (picture, error)) info.picture = picture;
        }

        info.opened = std::max (info.opened, written_at (folder / "editor.ini"));

        return info;
    }

    bool is_hidden (const Known_Project & known, const Project_Info & info) { return known.hidden != 0 && info.opened <= known.hidden; }

    void sort_projects (std::vector< Project_Info > & projects, bool by_name)
    {
        std::ranges::stable_sort (projects, [by_name] (const Project_Info & a, const Project_Info & b)
        {
            return by_name ? lower (a.name) < lower (b.name) : a.opened > b.opened;
        });
    }

    bool matches (const Project_Info & project, std::string_view text)
    {
        const std::string wanted = lower (std::string(text));

        return wanted.empty () || lower (project.name).find (wanted) != std::string::npos || lower (project.folder).find (wanted) != std::string::npos;
    }

}
