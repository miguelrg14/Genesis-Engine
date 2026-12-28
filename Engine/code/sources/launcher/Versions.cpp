// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Versions.hpp"

#include "core/Platform.hpp"
#include "launcher/Download.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;

namespace engine::launcher
{

    namespace
    {

        using Json = nlohmann::ordered_json;

        constexpr const char * record_name  = "installed.json";
        constexpr const char * partial_name = ".partial";

        constexpr const char * damaged = "The download arrived damaged and was thrown away. Try again.";

        std::string read_text (const fs::path & file)
        {
            std::ifstream in (file, std::ios::binary);

            return { std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >() };
        }

        /// Whole on the disk or an exception.
        void write_text (const fs::path & file, const std::string & text)
        {
            std::ofstream out (file, std::ios::binary | std::ios::trunc);
            out << text;
            out.close ();

            if (!out) throw Install_Error ("The disk did not take " + platform::to_utf8 (file.filename ()) + ".");
        }

        std::string megabytes (std::uint64_t bytes) { return std::to_string ((bytes + 999999) / 1000000) + " MB"; }

        /// A folder that install made for that version: not a link, and with its record.
        std::optional< Installed > read_installed (const fs::path & folder)
        {
            const std::optional< Version > version = Version::from_text (platform::to_utf8 (folder.filename ()));
            std::error_code error;

            if (!version || platform::to_utf8 (folder.filename ()) != version->to_text () || !fs::is_directory (fs::symlink_status (folder, error))) return std::nullopt;

            const Json json = Json::parse (read_text (folder / record_name), nullptr, false);

            if (!json.is_object ()) return std::nullopt;

            try
            {
                if (json.value ("version", "") != version->to_text ()) return std::nullopt;

                Installed installed { .version = *version, .folder = folder, .date = json.value ("date", std::int64_t(0)), .files = {} };

                for (const Json & file : json.at ("files"))
                {
                    installed.files.push_back ({ file.at ("name").get< std::string > (), file.at ("size").get< std::uint64_t > (), file.at ("crc").get< std::uint32_t > () });
                }

                return installed;
            }
            catch (const Json::exception & ) { return std::nullopt; }
        }

        std::string record_of (const Release & release, const std::vector< File_Info > & files)
        {
            const auto now = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now ().time_since_epoch ()).count ();

            Json json = { { "version", release.version.to_text () }, { "digest", "sha256:" + release.digest }, { "date", now }, { "files", Json::array () } };

            for (const File_Info & file : files) json["files"].push_back ({ { "name", file.name }, { "size", file.size }, { "crc", file.crc } });

            return json.dump (2) + "\n";
        }

    }

    std::uint64_t Installed::get_size () const
    {
        std::uint64_t size = 0;
        for (const File_Info & file : files) size += file.size;
        return size;
    }

    Fetch fetch_from_web ()
    {
        return [] (const Release & release, const std::function< bool (std::span< const std::uint8_t >) > & sink, std::stop_token stop)
        {
            const Download_Result result = download (release.url, sink, release.size, stop);

            if (result.status == Download_Result::Status::cancelled) throw Cancelled{};
            if (result.status == Download_Result::Status::done)      return;

            if (result.http == 0) throw Install_Error ("There is no connection. Try again.");
            if (result.http == 200) throw Install_Error (damaged);

            throw Install_Error ("GitHub did not give the file (error " + std::to_string (result.http) + ").");
        };
    }

    Fetch fetch_from_folder (fs::path folder)
    {
        return [folder] (const Release & release, const std::function< bool (std::span< const std::uint8_t >) > & sink, std::stop_token stop)
        {
            std::ifstream in (folder / platform::from_utf8 (release.url), std::ios::binary);

            if (!in) throw Install_Error ("The file of the release is not in the folder.");

            std::vector< std::uint8_t > buffer (64 * 1024);

            while (in)
            {
                if (stop.stop_requested ()) throw Cancelled{};

                in.read (reinterpret_cast< char * >(buffer.data ()), std::streamsize(buffer.size ()));

                if (in.gcount () > 0 && !sink (std::span(buffer).first (std::size_t(in.gcount ())))) throw Install_Error (damaged);
            }
        };
    }

    Versions::Versions (fs::path given_folder)
    :
        folder         (std::move(given_folder)),
        get_free_space ([] (const fs::path & place) { std::error_code error; const auto space = fs::space (place, error); return error ? ~std::uint64_t(0) : std::uint64_t(space.available); }),
        is_in_use      ([] (const fs::path & program) { return platform::is_in_use (program); }),
        recycle        ([] (const fs::path & path) { return platform::recycle (path); })
    {
    }

    std::vector< Installed > Versions::list () const
    {
        std::vector< Installed > installed;
        std::error_code          error;

        for (fs::directory_iterator each (folder, error), end; !error && each != end; each.increment (error))
        {
            if (auto one = read_installed (each->path ())) installed.push_back (std::move(*one));
        }

        std::ranges::sort (installed, [] (const Installed & a, const Installed & b) { return a.version > b.version; });

        return installed;
    }

    void Versions::install (const Release & release, const Fetch & fetch,
                            const std::function< void (Phase , std::uint64_t , std::uint64_t) > & progress, std::stop_token stop) const
    {
        const std::string name    = release.version.to_text ();
        const fs::path    target  = folder / name;
        const fs::path    partial = folder / partial_name;

        if (!release.is_usable || release.digest.size () != 64 || release.size == 0 || release.size > most_asset_size)
        {
            throw Install_Error ("This release has no file that can be checked: it is not installed.");
        }

        if (is_in_use (target / editor_name)) throw Install_Error (name + " is open. Close it to install it again.");

        const auto step = [&] (Phase phase, std::uint64_t done, std::uint64_t total)
        {
            if (progress) progress (phase, done, total);
            if (stop.stop_requested ()) throw Cancelled{};
        };

        const auto need_room = [&] (std::uint64_t needed)
        {
            const std::uint64_t free = get_free_space (folder);

            if (free < needed) throw Install_Error (megabytes (needed) + " are needed and there are " + std::to_string (free / 1000000) + " on " + platform::to_utf8 (folder.root_name ()) + ".");
        };

        clean_partial ();
        fs::create_directories (partial);

        try
        {
            // The zip and, about, twice as much unpacked.
            need_room (release.size * 3);

            const fs::path zip_file = partial / (name + ".zip");

            std::vector< std::uint8_t > zip;                    // shortcut: whole in memory; map the file if a release weighs hundreds of MB
            zip.reserve (std::size_t(release.size));

            {
                std::ofstream out (zip_file, std::ios::binary);

                step (Phase::downloading, 0, release.size);

                fetch (release, [&] (std::span< const std::uint8_t > bytes)
                {
                    if (zip.size () + bytes.size () > release.size) return false;

                    zip.insert (zip.end (), bytes.begin (), bytes.end ());
                    out.write (reinterpret_cast< const char * >(bytes.data ()), std::streamsize(bytes.size ()));

                    if (progress) progress (Phase::downloading, zip.size (), release.size);

                    return bool(out);    // Cancelling is not damage: each fetch looks at the stop token.
                }, stop);

                if (stop.stop_requested ()) throw Cancelled{};

                out.close ();
                if (!out) throw Install_Error ("The disk did not take the download.");
            }

            step (Phase::checking, 0, 1);

            if (zip.size () != release.size || compute_sha256 (zip) != release.digest) throw Install_Error (damaged);

            std::uint64_t unpacked = 0;
            for (const Zip_Entry & entry : read_entries (zip)) unpacked += entry.size;

            need_room (unpacked);

            const fs::path into = partial / name;
            fs::create_directories (into);

            const std::vector< File_Info > files = extract (zip, into, [&] (std::uint64_t done, std::uint64_t total) { step (Phase::unpacking, done, total); }, stop);

            if (std::ranges::none_of (files, [] (const File_Info & file) { return file.name == editor_name; })) throw Install_Error ("The file has no engine inside: it is not installed.");

            step (Phase::finishing, 0, 1);

            write_text (into / record_name, record_of (release, files));

            // The rename is the only moment in which the version exists.
            std::error_code error;

            if (fs::exists (target))
            {
                fs::rename (target, partial / "old", error);
                if (error) throw Install_Error (name + " cannot be replaced: something is using its folder.");
            }

            // An antivirus may hold a file that it has just seen appear.
            for (int tries = 0; ; ++tries)
            {
                fs::rename (into, target, error);
                if (!error) break;

                if (tries == 20)
                {
                    std::error_code ignored;                    // the one that there was goes back
                    fs::rename (partial / "old", target, ignored);

                    throw Install_Error ("Windows did not let the folder of " + name + " get its name. Try again.");
                }

                std::this_thread::sleep_for (std::chrono::milliseconds (100));
            }
        }
        catch (const Cancelled & )     { clean_partial (); throw; }
        catch (const Install_Error & ) { clean_partial (); throw; }
        catch (const std::exception & exception)
        {
            clean_partial ();
            throw Install_Error (std::string("It could not be installed. ") + exception.what ());
        }

        clean_partial ();
    }

    std::vector< std::string > Versions::check_files (const Installed & installed) const
    {
        std::vector< std::string > wrong;

        for (const File_Info & file : installed.files)
        {
            const fs::path  path = installed.folder / platform::from_utf8 (file.name);
            std::error_code error;

            if (fs::file_size (path, error) != file.size || error) { wrong.push_back (file.name); continue; }

            const std::string bytes = read_text (path);

            if (compute_crc32 ({ reinterpret_cast< const std::uint8_t * >(bytes.data ()), bytes.size () }) != file.crc) wrong.push_back (file.name);
        }

        return wrong;
    }

    Removal Versions::remove (const Version & version) const
    {
        const fs::path target = folder / version.to_text ();

        if (!read_installed (target))         return Removal::not_ours;
        if (is_in_use (target / editor_name)) return Removal::in_use;

        return recycle (target) ? Removal::removed : Removal::failed;
    }

    void Versions::clean_partial () const
    {
        std::error_code error;
        fs::remove_all (folder / partial_name, error);
    }

    std::optional< Version > read_build_version (const fs::path & folder)
    {
        const Json json = Json::parse (read_text (folder / "version.json"), nullptr, false);

        if (!json.is_object () || !json.contains ("version") || !json["version"].is_string ()) return std::nullopt;

        return Version::from_text (json["version"].get< std::string > ());
    }

    std::string Launcher_Settings::to_text () const
    {
        Json json = { { "path", path }, { "default", default_engine }, { "previews", previews }, { "shortcut", shortcut_version }, { "builds", Json::array () } };

        for (const Build & build : builds) json["builds"].push_back ({ { "name", build.name }, { "folder", platform::to_utf8 (build.folder) } });

        return json.dump (2) + "\n";
    }

    Launcher_Settings Launcher_Settings::from_text (const std::string & text)
    {
        Launcher_Settings settings;

        const Json json = Json::parse (text, nullptr, false);

        if (!json.is_object ()) return settings;

        try
        {
            settings.path           = json.value ("path",     "");
            settings.default_engine = json.value ("default",  "");
            settings.previews       = json.value ("previews", false);
            settings.shortcut_version = json.value ("shortcut", "");

            if (const auto builds = json.find ("builds"); builds != json.end ())
            {
                for (const Json & build : *builds) settings.builds.push_back ({ build.at ("name").get< std::string > (), platform::from_utf8 (build.at ("folder").get< std::string > ()) });
            }
        }
        catch (const Json::exception & ) {}

        return settings;
    }

    bool keep_answer (const fs::path & file, const std::string & text)
    {
        if (!read_releases (text)) return false;

        std::error_code error;
        fs::create_directories (file.parent_path (), error);

        fs::path written = file;
        written += ".tmp";

        {
            std::ofstream out (written, std::ios::binary | std::ios::trunc);
            out << text;
            out.close ();

            if (!out) return false;
        }

        fs::rename (written, file, error);

        return !error;
    }

}
