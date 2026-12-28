// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Releases.hpp"

#include "launcher/Download.hpp"
#include "launcher/Zip.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>

namespace engine::launcher
{

    namespace
    {

        using Json = nlohmann::json;

        /// The text of a key, or empty if it is not a text.
        std::string text_of (const Json & object, const char * key)
        {
            const auto found = object.find (key);

            return found != object.end () && found->is_string () ? found->get< std::string > () : std::string{};
        }

        bool flag_of (const Json & object, const char * key)
        {
            const auto found = object.find (key);

            return found != object.end () && found->is_boolean () && found->get< bool > ();
        }

        /// The file of the engine of a release, if everything about it is right.
        void take_asset (Release & release, const Json & asset, bool local)
        {
            const std::string digest = text_of (asset, "digest"), url = text_of (asset, "browser_download_url");
            const auto        size   = asset.find ("size");

            constexpr std::string_view kind = "sha256:";

            if (size == asset.end () || !size->is_number_unsigned () || size->get< std::uint64_t > () == 0 || size->get< std::uint64_t > () > most_asset_size) return;
            if (!digest.starts_with (kind) || digest.size () != kind.size () + 64) return;

            std::string hex = digest.substr (kind.size ());

            for (char & letter : hex)
            {
                if (!std::isxdigit (static_cast< unsigned char >(letter))) return;
                letter = char(std::tolower (static_cast< unsigned char >(letter)));
            }

            // Of a folder, a plain name; of GitHub, an address of GitHub.
            const bool is_fine = local ? find_name_problem (url).empty () && url.find_first_of ("/\\") == std::string::npos
                                       : url.starts_with ("https://github.com/") && is_allowed_address (url);

            if (!is_fine) return;

            release.digest    = std::move(hex);
            release.url       = url;
            release.size      = size->get< std::uint64_t > ();
            release.is_usable = true;
        }

        std::string without_links (std::string_view line)
        {
            std::string text;

            for (std::size_t i = 0; i < line.size (); ++i)
            {
                // "[words](address)" leaves the words.
                if (line[i] == '[')
                {
                    const std::size_t close = line.find ("](", i), end = close == std::string_view::npos ? close : line.find (')', close);

                    if (end != std::string_view::npos)
                    {
                        text += line.substr (i + 1, close - i - 1);
                        i = end;
                        continue;
                    }
                }

                if (line[i] != '*' && line[i] != '`') text += line[i];
            }

            return text;
        }

    }

    std::optional< std::vector< Release > > read_releases (const std::string & text, bool local)
    {
        const Json json = Json::parse (text, nullptr, false);

        if (!json.is_array ()) return std::nullopt;

        std::vector< Release > releases;

        for (const Json & item : json)
        {
            if (!item.is_object () || flag_of (item, "draft")) continue;

            const std::optional< Version > version = Version::from_text (text_of (item, "tag_name"));

            if (!version) continue;

            Release release;
            release.version    = *version;
            release.date       = text_of (item, "published_at");
            release.notes      = text_of (item, "body");
            release.page       = text_of (item, "html_url");
            release.is_preview = flag_of (item, "prerelease") || !version->preview.empty ();

            if (const auto assets = item.find ("assets"); assets != item.end () && assets->is_array ())
            {
                for (const Json & asset : *assets)
                {
                    if (!asset.is_object ()) continue;

                    const std::string name = text_of (asset, "name");

                    if (name == "Genesis_Launcher.exe") release.has_launcher = true;
                    if (name == asset_name)             take_asset (release, asset, local);
                }
            }

            releases.push_back (std::move(release));
        }

        std::ranges::stable_sort (releases, [] (const Release & a, const Release & b) { return a.version > b.version; });

        return releases;
    }

    const Release * find_newest (std::span< const Release > releases, bool previews)
    {
        const auto found = std::ranges::find_if (releases, [previews] (const Release & release) { return release.is_usable && (previews || !release.is_preview); });

        return found == releases.end () ? nullptr : &*found;
    }

    const Release * find_newer_launcher (std::span< const Release > releases, const Version & current, bool previews)
    {
        const auto found = std::ranges::find_if (releases, [previews] (const Release & release) { return release.has_launcher && (previews || !release.is_preview); });

        return found == releases.end () || !(found->version > current) ? nullptr : &*found;
    }

    std::vector< Note > read_notes (std::string_view markdown)
    {
        std::vector< Note > notes;

        while (!markdown.empty ())
        {
            std::string_view line = markdown.substr (0, markdown.find ('\n'));
            markdown.remove_prefix (std::min (markdown.size (), line.size () + 1));

            while (!line.empty () && (line.back () == '\r' || line.back () == ' ')) line.remove_suffix (1);
            while (!line.empty () && line.front () == ' ') line.remove_prefix (1);

            if (line.empty () || line.starts_with ("<!--") || line.find ("Full Changelog") != std::string_view::npos) continue;

            Note::Kind kind = Note::Kind::text;

            if (line.front () == '#')
            {
                kind = Note::Kind::title;
                while (!line.empty () && (line.front () == '#' || line.front () == ' ')) line.remove_prefix (1);
            }
            else if (line.starts_with ("- ") || line.starts_with ("* "))
            {
                kind = Note::Kind::point;
                line.remove_prefix (2);
            }

            if (std::string text = without_links (line); !text.empty ()) notes.push_back ({ kind, std::move(text) });
        }

        return notes;
    }

}
