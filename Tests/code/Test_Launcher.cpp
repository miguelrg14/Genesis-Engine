// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <core/Platform.hpp>
#include <core/Project.hpp>
#include <launcher/Backup.hpp>
#include <launcher/Download.hpp>
#include <launcher/Open_Choice.hpp>
#include <launcher/Project_List.hpp>
#include <launcher/Releases.hpp>
#include <launcher/Versions.hpp>
#include <launcher/Zip.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using namespace engine;
using namespace engine::launcher;

namespace
{

    struct Folder
    {
        fs::path path = fs::temp_directory_path () / ("genesis_launcher_" + std::to_string (std::chrono::steady_clock::now ().time_since_epoch ().count ()));

        Folder () { fs::create_directories (path); }
       ~Folder () { std::error_code error; fs::remove_all (path, error); }
    };

    using Bytes = std::vector< std::uint8_t >;

    Bytes bytes (const std::string & text) { return { text.begin (), text.end () }; }

    void write (const fs::path & path, const std::string & text)
    {
        fs::create_directories (path.parent_path ());
        std::ofstream (path, std::ios::binary) << text;
    }

    template< typename Function >
    bool fails (Function && function)
    {
        try { function (); } catch (const std::exception & ) { return true; }
        return false;
    }

    // ---- A zip made by hand, to make the hostile ones too.

    struct Item
    {
        std::string   name;
        std::string   data;
        bool          deflated   = false;
        std::int64_t  false_size = -1;
        bool          false_crc  = false;
        std::uint32_t attributes = 0;
        std::uint16_t made_by    = 20;
    };

    void put (Bytes & out, std::uint64_t value, int count) { for (int i = 0; i < count; ++i) out.push_back (std::uint8_t(value >> (8 * i))); }

    Bytes make_zip (const std::vector< Item > & items)
    {
        Bytes zip, list;

        for (const Item & item : items)
        {
            Bytes packed = bytes (item.data);

            if (item.deflated)          // one block of deflate that stores: valid and needs no compressor
            {
                Bytes block { 1 };
                put (block, item.data.size (), 2);
                put (block, ~item.data.size (), 2);
                block.insert (block.end (), packed.begin (), packed.end ());
                packed = block;
            }

            const std::uint64_t size   = item.false_size >= 0 ? std::uint64_t(item.false_size) : item.data.size ();
            const std::uint32_t crc    = compute_crc32 (bytes (item.data)) ^ (item.false_crc ? 1u : 0u);
            const std::uint64_t offset = zip.size ();

            const auto fields = [&] (Bytes & out)
            {
                put (out, 0, 2); put (out, item.deflated ? 8 : 0, 2); put (out, 0, 4);
                put (out, crc, 4); put (out, packed.size (), 4); put (out, size, 4); put (out, item.name.size (), 2);
            };

            put (zip, 0x04034b50, 4); put (zip, 20, 2); fields (zip); put (zip, 0, 2);
            zip.insert (zip.end (), item.name.begin (), item.name.end ());
            zip.insert (zip.end (), packed.begin (), packed.end ());

            put (list, 0x02014b50, 4); put (list, item.made_by, 2); put (list, 20, 2); fields (list);
            put (list, 0, 2); put (list, 0, 2); put (list, 0, 2); put (list, 0, 2); put (list, item.attributes, 4); put (list, offset, 4);
            list.insert (list.end (), item.name.begin (), item.name.end ());
        }

        const std::uint64_t at = zip.size ();
        zip.insert (zip.end (), list.begin (), list.end ());

        put (zip, 0x06054b50, 4); put (zip, 0, 4); put (zip, items.size (), 2); put (zip, items.size (), 2);
        put (zip, list.size (), 4); put (zip, at, 4); put (zip, 0, 2);

        return zip;
    }

    Bytes make_engine_zip (const std::string & program = "the editor")
    {
        return make_zip ({ { "top/", "" }, { "top/Genesis_Engine.exe", program, true }, { "top/assets/shaders/lit.vert", "shader" } });
    }

    Release release_of (const Bytes & zip, const char * version = "3.0.0")
    {
        Release release;
        release.version   = *Version::from_text (version);
        release.url       = asset_name;
        release.digest    = compute_sha256 (zip);
        release.size      = zip.size ();
        release.is_usable = true;
        return release;
    }

    Fetch give (Bytes zip)
    {
        return [zip] (const Release & , const auto & sink, std::stop_token) { sink (zip); };
    }

    /// Without the recycle bin: the folders of a test go away for good.
    Versions versions_in (const fs::path & folder)
    {
        Versions versions (folder);
        versions.recycle = [] (const fs::path & path) { std::error_code error; fs::remove_all (path, error); return !error; };
        return versions;
    }

    /// Nothing in the folder but, maybe, an empty ".partial".
    bool is_clean (const fs::path & folder)
    {
        std::error_code error;

        for (const auto & entry : fs::recursive_directory_iterator (folder, error)) if (entry.path ().filename () != ".partial") return false;

        return true;
    }

    std::string release_json (const std::string & tag, const std::string & asset, const std::string & digest, const std::string & url, bool preview = false)
    {
        return R"({ "tag_name": ")" + tag + R"(", "draft": false, "prerelease": )" + (preview ? "true" : "false") + R"(, "published_at": "2027-01-04T10:00:00Z",
                    "body": null, "html_url": "https://github.com/a/b/releases/tag/)" + tag + R"(",
                    "assets": [ { "name": ")" + asset + R"(", "size": 100, )" + (digest.empty () ? "\"digest\": null" : "\"digest\": \"" + digest + "\"")
             + R"(, "browser_download_url": ")" + url + R"(" } ] })";
    }

    const std::string good_digest = "sha256:" + std::string(64, 'a');
    const std::string good_url    = "https://github.com/a/b/releases/download/v3.0.0/Genesis_Engine-windows-x64.zip";

}

// ---- Zip

TEST (a_zip_that_leaves_its_folder_writes_nothing)
{
    for (const char * name : { "top/../evil", "../evil", "top/..\\..\\evil", "/evil", "\\evil", "C:/evil", "C:evil", "top/a:stream", "top//evil", "top/./evil", "top/...", "\\\\server\\share\\x" })
    {
        Folder folder;
        const Bytes zip = make_zip ({ { "top/first", "data" }, { name, "evil" } });

        CHECK (fails ([&] { extract (zip, folder.path); }));
        CHECK (is_clean (folder.path));
    }
}

TEST (reserved_names_are_refused)
{
    for (const char * name : { "CON", "con.txt", "a/NUL", "a/Aux.c", "a/com1", "a/LPT9.x", "a/CON .txt", "a/COM\xC2\xB9", "a/CONIN$", "a/dot.", "a/space ", "a ./b",
                               "a/<b", "a/b|c", "a/b?", "a/*", "a/b\"", "a/\x01", "a/\xff\xfe" })
    {
        CHECK (!find_name_problem (name).empty ());
    }

    for (const char * name : { "a/b.txt", "assets/", "a/console.log", "a/com10", "a/\xC3\xB1 and space.png", ".genesis/picture.bmp" }) CHECK (find_name_problem (name).empty ());

    CHECK (fails ([] { read_entries (make_zip ({ { "top/a", "1" }, { "top/A", "2" } })); }));                    // repeated
    CHECK (fails ([] { read_entries (make_zip ({ { "top/a", "1" }, { "top/a/b", "2" } })); }));                  // a file used as a folder
    CHECK (fails ([] { read_entries (make_zip ({ { "one/a", "1" }, { "two/b", "2" } })); }));                    // two top folders
    CHECK (fails ([] { read_entries (make_zip ({ { "loose", "1" } })); }));
    CHECK (fails ([] { read_entries (make_zip ({ { "top/link", "x", false, -1, false, 0xA1FF0000u, 0x0314 } })); }));    // a link of Unix
    CHECK (fails ([] { read_entries (make_zip ({ { "top/point", "x", false, -1, false, 0x400u } })); }));               // a reparse point
}

TEST (a_zip_over_the_limits_is_refused)
{
    const Bytes zip = make_zip ({ { "top/a", "12345" }, { "top/b", "12345" } });

    CHECK (!fails ([&] { read_entries (zip, { 2, 10 }); }));
    CHECK ( fails ([&] { read_entries (zip, { 1, 10 }); }));
    CHECK ( fails ([&] { read_entries (zip, { 2,  9 }); }));
}

TEST (a_zip_with_a_false_size_or_crc_is_refused)
{
    for (const Item & item : { Item{ "top/a", "some data", true, 3 }, Item{ "top/a", "some data", true, 100 }, Item{ "top/a", "some data", false, 3 },
                               Item{ "top/a", "some data", false, -1, true }, Item{ "top/a", "some data", true, -1, true } })
    {
        Folder folder;

        CHECK (fails ([&] { extract (make_zip ({ item }), folder.path); }));
    }
}

TEST (a_cut_zip_is_refused)
{
    const Bytes whole = make_engine_zip ();

    for (const std::size_t length : { std::size_t(0), std::size_t(10), whole.size () / 2, whole.size () - 1 })
    {
        CHECK (fails ([&] { read_entries (std::span(whole).first (length)); }));
    }

    Bytes broken = whole;
    broken[whole.size () - 6] = 0xF0;                       // where the list says it is
    CHECK (fails ([&] { read_entries (broken); }));
}

TEST (a_zip_with_backslashes_is_read)
{
    Folder folder;
    const auto files = extract (make_zip ({ { "top\\assets\\a.txt", "text", true }, { "top\\b", "" } }), folder.path);

    CHECK (files.size () == 2);
    CHECK (files[0].name == "assets/a.txt" && files[0].size == 4);
    CHECK (fs::file_size (folder.path / "assets/a.txt") == 4);
    CHECK (fs::file_size (folder.path / "b") == 0);
}

TEST (sha256_of_known_texts)
{
    CHECK (compute_sha256 (bytes (""))    == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK (compute_sha256 (bytes ("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK (compute_crc32  (bytes ("123456789")) == 0xCBF43926u);
}

TEST (only_https_and_this_repository_are_asked)
{
    CHECK (is_allowed_address (releases_address));
    CHECK (is_allowed_address (good_url));

    for (const char * address : { "http://github.com/a", "https://github.com.evil.example/a", "https://evil.example/a", "https://api.github.com/repositories/1/releases",
                                  "https://user@github.com/a", "file:///c:/a", "github.com/a", "" })
    {
        CHECK (!is_allowed_address (address));
    }
}

// ---- Releases

TEST (releases_of_the_old_demos_cannot_be_installed)
{
    const auto releases = read_releases ("[" + release_json ("v2.0.0", "ECS_Engine-windows-x64.zip", good_digest, good_url) + ","
                                             + release_json ("v1.0.0", "ECS_Engine-windows-x64.zip", "",          good_url) + "]");

    CHECK (releases && releases->size () == 2);
    CHECK (releases && !releases->front ().is_usable && releases->front ().url.empty ());
    CHECK (releases && !find_newest (*releases, true));
}

TEST (a_release_without_digest_cannot_be_installed)
{
    const auto one = [] (const std::string & digest, const std::string & url)
    {
        const auto releases = read_releases ("[" + release_json ("v3.0.0", asset_name, digest, url) + "]");
        return releases && releases->size () == 1 && releases->front ().is_usable;
    };

    CHECK ( one (good_digest, good_url));
    CHECK (!one ("", good_url));
    CHECK (!one ("sha1:" + std::string(64, 'a'), good_url));
    CHECK (!one ("sha256:" + std::string(63, 'a'), good_url));
    CHECK (!one ("sha256:" + std::string(64, 'g'), good_url));
    CHECK (!one (good_digest, "http://github.com/a/b/releases/download/v3.0.0/x.zip"));
    CHECK (!one (good_digest, "https://evil.example/Genesis_Engine-windows-x64.zip"));

    // A tag that is not a version does not become the name of a folder.
    const auto releases = read_releases ("[" + release_json ("v3.0.0/..", asset_name, good_digest, good_url) + "]");
    CHECK (releases && releases->empty ());
}

TEST (a_tag_that_is_not_a_version_is_refused)
{
    for (const char * tag : { "v3", "3.0.0-..", "3.0.0/..", "3.0.0 ", " 3.0.0", "3.0.0-a b", "3.0.0-\\x", "" }) CHECK (!Version::from_text (tag));
}

TEST (previews_are_hidden_unless_asked)
{
    const auto releases = read_releases ("[" + release_json ("v3.0.0", asset_name, good_digest, good_url) + ","
                                             + release_json ("v3.1.0-beta.1", asset_name, good_digest, good_url, true) + "]");

    CHECK (releases && find_newest (*releases, false) && find_newest (*releases, false)->version.to_text () == "3.0.0");
    CHECK (releases && find_newest (*releases, true)  && find_newest (*releases, true) ->version.to_text () == "3.1.0-beta.1");
}

TEST (an_answer_that_is_not_json_keeps_the_last_one)
{
    Folder folder;
    const fs::path file = folder.path / "releases.json";

    CHECK (keep_answer (file, "[]"));
    CHECK (!keep_answer (file, "<html>"));
    CHECK (!keep_answer (file, "{ \"message\": \"API rate limit exceeded\" }"));
    CHECK (fs::file_size (file) == 2);
}

TEST (notes_become_titles_and_points)
{
    const auto notes = read_notes ("## What is new\r\n\r\n- **Fast** lists, see [the guide](https://x)\r\n* `code`\r\nPlain text\r\n\r\n**Full Changelog**: https://x\r\n");

    CHECK (notes.size () == 4);
    CHECK (notes[0].kind == Note::Kind::title && notes[0].text == "What is new");
    CHECK (notes[1].kind == Note::Kind::point && notes[1].text == "Fast lists, see the guide");
    CHECK (notes[2].kind == Note::Kind::point && notes[2].text == "code");
    CHECK (notes[3].kind == Note::Kind::text  && notes[3].text == "Plain text");
}

// ---- Versions

TEST (an_install_appears_only_when_it_is_whole)
{
    Folder folder;
    const Versions versions = versions_in (folder.path);
    const Bytes    zip      = make_engine_zip ();

    bool seen_before_the_end = false;

    versions.install (release_of (zip), give (zip), [&] (Phase , std::uint64_t , std::uint64_t) { seen_before_the_end |= fs::exists (folder.path / "3.0.0"); });

    CHECK (!seen_before_the_end);

    const auto list = versions.list ();

    CHECK (list.size () == 1 && list[0].version.to_text () == "3.0.0" && list[0].files.size () == 2);
    CHECK (list.size () == 1 && list[0].get_size () == 16);
    CHECK (!fs::exists (folder.path / ".partial/3.0.0.zip"));
}

TEST (a_cancelled_install_leaves_nothing)
{
    for (const Phase when : { Phase::downloading, Phase::checking, Phase::unpacking, Phase::finishing })
    {
        Folder folder;
        const Bytes      zip = make_engine_zip ();
        std::stop_source stop;
        bool             cancelled = false;

        try
        {
            versions_in (folder.path).install (release_of (zip), give (zip),
                [&] (Phase phase, std::uint64_t , std::uint64_t) { if (phase == when) stop.request_stop (); }, stop.get_token ());
        }
        catch (const Cancelled & ) { cancelled = true; }

        CHECK (cancelled);
        CHECK (is_clean (folder.path));
    }
}

TEST (cancelling_in_the_middle_of_a_download_is_not_damage)
{
    Folder folder;
    const Bytes      zip = make_engine_zip ();
    std::stop_source stop;
    bool             cancelled = false;

    { std::ofstream (folder.path / "release.zip", std::ios::binary).write (reinterpret_cast< const char * >(zip.data ()), std::streamsize(zip.size ())); }

    Release release = release_of (zip);
    release.url = "release.zip";

    try
    {
        versions_in (folder.path / "versions").install (release, fetch_from_folder (folder.path),
            [&] (Phase , std::uint64_t done, std::uint64_t ) { if (done > 0) stop.request_stop (); }, stop.get_token ());
    }
    catch (const Cancelled & ) { cancelled = true; }

    CHECK (cancelled);
    CHECK (is_clean (folder.path / "versions"));
}

TEST (a_wrong_checksum_leaves_nothing)
{
    Folder folder;
    const Bytes zip = make_engine_zip ();

    Release wrong = release_of (zip);
    wrong.digest  = std::string(64, '0');

    Release longer = release_of (zip);
    longer.size   += 1;

    Release shorter = release_of (zip);
    shorter.size   -= 1;                                    // more bytes than it said

    Release missing = release_of (zip);
    missing.digest.clear ();

    for (const Release & release : { wrong, longer, shorter, missing })
    {
        CHECK (fails ([&] { versions_in (folder.path).install (release, give (zip)); }));
        CHECK (is_clean (folder.path));
    }

    // Without the editor inside it is not an engine.
    const Bytes other = make_zip ({ { "top/readme", "x" } });
    CHECK (fails ([&] { versions_in (folder.path).install (release_of (other), give (other)); }));
    CHECK (is_clean (folder.path));
}

TEST (a_full_disk_is_seen_before_downloading)
{
    Folder folder;
    Versions versions = versions_in (folder.path);
    versions.get_free_space = [] (const fs::path & ) { return std::uint64_t(10); };

    const Bytes zip     = make_engine_zip ();
    bool        fetched = false;
    std::string text;

    try { versions.install (release_of (zip), [&] (const Release & , const auto & , std::stop_token) { fetched = true; }); }
    catch (const Install_Error & error) { text = error.what (); }

    CHECK (!fetched);
    CHECK (text.find ("needed") != std::string::npos);
    CHECK (is_clean (folder.path));
}

TEST (what_a_power_cut_left_is_cleaned)
{
    Folder folder;
    write (folder.path / ".partial/3.0.0.zip", "half");
    write (folder.path / ".partial/3.0.0/Genesis_Engine.exe", "half");

    const Versions versions = versions_in (folder.path);

    CHECK (versions.list ().empty ());
    versions.clean_partial ();
    CHECK (!fs::exists (folder.path / ".partial"));
}

TEST (installing_again_replaces_a_damaged_one)
{
    Folder folder;
    const Versions versions = versions_in (folder.path);
    const Bytes    zip      = make_engine_zip ();

    versions.install (release_of (zip), give (zip));
    write (folder.path / "3.0.0/Genesis_Engine.exe", "damaged");
    write (folder.path / "3.0.0/extra", "x");

    versions.install (release_of (zip), give (zip));

    CHECK (versions.check_files (versions.list ().at (0)).empty ());
    CHECK (!fs::exists (folder.path / "3.0.0/extra"));
    CHECK (!fs::exists (folder.path / ".partial/old"));
}

TEST (a_failed_install_leaves_the_version_that_there_was)
{
    Folder folder;
    const Versions versions = versions_in (folder.path);
    const Bytes    zip      = make_engine_zip ();

    versions.install (release_of (zip), give (zip));

    // Something holds a file of the new one when it is about to get its name.
    std::ifstream held;
    bool          failed = false;

    try
    {
        versions.install (release_of (zip), give (zip), [&] (Phase phase, std::uint64_t , std::uint64_t )
        {
            if (phase == Phase::finishing) held.open (folder.path / ".partial/3.0.0/Genesis_Engine.exe");
        });
    }
    catch (const Install_Error & ) { failed = true; }

    CHECK (held.is_open ());
    CHECK (failed);
    CHECK (versions.list ().size () == 1);
    CHECK (versions.check_files (versions.list ().at (0)).empty ());
}

TEST (a_changed_file_is_found)
{
    Folder folder;
    const Versions versions = versions_in (folder.path);
    const Bytes    zip      = make_engine_zip ();

    versions.install (release_of (zip), give (zip));
    write (folder.path / "3.0.0/assets/shaders/lit.vert", "shadeR");

    CHECK (versions.check_files (versions.list ().at (0)) == std::vector< std::string >{ "assets/shaders/lit.vert" });
}

TEST (a_version_in_use_is_not_removed)
{
    Folder folder;
    Versions    versions = versions_in (folder.path);
    const Bytes zip      = make_engine_zip ();

    versions.install (release_of (zip), give (zip));

    const Version version = *Version::from_text ("3.0.0");

    versions.is_in_use = [] (const fs::path & ) { return true; };
    CHECK (versions.remove (version) == Removal::in_use);
    CHECK (fails ([&] { versions.install (release_of (zip), give (zip)); }));
    CHECK (versions.list ().size () == 1);

    versions.is_in_use = [] (const fs::path & ) { return false; };
    CHECK (versions.remove (version) == Removal::removed);
    CHECK (versions.list ().empty ());

    // A folder that the launcher did not make stays.
    write (folder.path / "3.0.0/Genesis_Engine.exe", "of the user");
    CHECK (versions.remove (version) == Removal::not_ours);
    CHECK (fs::exists (folder.path / "3.0.0/Genesis_Engine.exe"));
}

TEST (a_running_program_is_seen_as_in_use)
{
    CHECK ( platform::is_in_use (platform::get_executable ()));

    Folder folder;
    write (folder.path / "a.exe", "x");

    CHECK (!platform::is_in_use (folder.path / "a.exe"));
    CHECK (!platform::is_in_use (folder.path / "nothing.exe"));
}

TEST (the_settings_of_the_launcher_go_to_text_and_back)
{
    Launcher_Settings settings;
    settings.path           = "D:/Genesis_Launcher.exe";
    settings.default_engine = "3.0.0";
    settings.previews       = true;
    settings.builds.push_back ({ "My build", platform::from_utf8 ("D:/c\xC3\xB3" "digo") });

    const auto back = Launcher_Settings::from_text (settings.to_text ());

    CHECK (back.to_text () == settings.to_text ());
    CHECK (Launcher_Settings::from_text ("nonsense").builds.empty ());

    Folder folder;
    CHECK (!read_build_version (folder.path));
    write (folder.path / "version.json", "{ \"version\": \"3.1.0-dev\" }");
    CHECK (read_build_version (folder.path) == Version::from_text ("3.1.0-dev"));
}

// ---- Projects

TEST (which_version_opens_a_project)
{
    const auto engine = [] (const char * version) { return Engine_Ref{ version, Version::from_text (version), false }; };

    using Action = Open_Choice::Action;

    const std::vector< Engine_Ref > both { engine ("3.0.0"), engine ("3.0.2"), engine ("3.1.0"), engine ("3.2.0-beta") };

    // The same, or the same major.minor with a higher patch.
    auto choice = choose ("3.0.0", both, "");
    CHECK (choice.action == Action::open && choice.engine == "3.0.0" && !choice.needs_copy);

    choice = choose ("3.0.1", both, "");
    CHECK (choice.action == Action::open && choice.engine == "3.0.2");

    // Only a newer one.
    choice = choose ("3.0.0", std::vector{ engine ("3.1.0") }, "");
    CHECK (choice.action == Action::ask_newer && choice.engine == "3.1.0" && choice.needs_copy && choice.made_with == Version::from_text ("3.0.0"));

    // Only an older one.
    choice = choose ("3.1.0", std::vector{ engine ("3.0.0") }, "");
    CHECK (choice.action == Action::ask_older && choice.engine == "3.0.0" && choice.needs_copy);

    // Unknown: the default, with a copy. A preview is never it by itself.
    choice = choose ("", both, "");
    CHECK (choice.action == Action::open && choice.engine == "3.1.0" && choice.needs_copy);
    CHECK (choose ("", both, "3.0.0").engine == "3.0.0");

    // The one of "Open with" asks once.
    choice = choose ("3.0.0", both, "", "3.1.0");
    CHECK (choice.action == Action::ask_newer && choice.engine == "3.1.0");
    choice = choose ("3.0.0", both, "", "3.1.0", accept_text ("3.0.0", "3.1.0"));
    CHECK (choice.action == Action::open && choice.engine == "3.1.0" && choice.needs_copy);
    CHECK (choose ("3.0.0", both, "", "9.9.9").engine == "3.0.0");                   // not installed any more

    CHECK (choose ("3.0.0", {}, "").action == Action::nothing_installed);
}

TEST (recent_projects_of_the_editor_join_the_list)
{
    Project_List list;
    list.find_or_add ("D:/Games/Fox").opened = 5;
    list.merge_recent ({ "d:\\games\\fox\\", "D:/Games/Other" });

    CHECK (list.all.size () == 2);
    CHECK (Project_List::from_text (list.to_text ()).to_text () == list.to_text ());
    CHECK (Project_List::from_text ("{").all.empty ());
}

TEST (the_same_folder_written_in_two_ways_is_one)
{
    Project_List list;
    list.find_or_add ("D:/Games/Fox");

    for (const char * other : { "d:/games/FOX", "D:\\Games\\Fox\\", "D:/Games/./x/../Fox" }) list.find_or_add (other);

    CHECK (list.all.size () == 1);
}

TEST (a_hidden_project_returns_when_it_is_opened)
{
    Folder folder;
    write (folder.path / "project.json", "{ \"name\": \"Fox\", \"engine\": \"3.0.0\" }");

    Project_List list;
    Known_Project & known = list.find_or_add (folder.path);

    Project_Info info = read_project_info (known);
    CHECK (info.exists && info.name == "Fox" && info.made_with == "3.0.0" && info.picture.empty ());
    CHECK (!is_hidden (known, info));

    known.hidden = 4000000000;
    CHECK (is_hidden (known, info));

    known.opened = known.hidden + 1;
    CHECK (!is_hidden (known, read_project_info (known)));

    Known_Project gone { .folder = "Q:/not/there" };
    CHECK (!read_project_info (gone).exists && read_project_info (gone).name == "there");

    std::vector< Project_Info > projects { { .folder = "a", .name = "beta", .opened = 2 }, { .folder = "b", .name = "Alpha", .opened = 1 } };
    sort_projects (projects, true);
    CHECK (projects[0].name == "Alpha");
    sort_projects (projects, false);
    CHECK (projects[0].name == "beta");
    CHECK (matches (projects[0], "BET") && matches (projects[0], "") && !matches (projects[0], "gamma"));
}

TEST (a_backup_has_what_the_engine_rewrites)
{
    Folder folder;
    const fs::path project = folder.path / "game", backups = folder.path / "backups";

    for (const char * file : { "project.json", "assets/scenes/a.json", "assets/scripts/b.lua", "assets/scripts/F.cs", "assets/shaders/c.vert", "assets/shaders/c.frag", "assets/textures/d.png", "assets/models/e.glb" })
    {
        write (project / file, "x");
    }

    const fs::path copy = make_backup (project, backups);

    for (const char * file : { "project.json", "assets/scenes/a.json", "assets/scripts/b.lua", "assets/scripts/F.cs", "assets/shaders/c.vert", "assets/shaders/c.frag" }) CHECK (fs::exists (copy / file));

    CHECK (!fs::exists (copy / "assets/textures") && !fs::exists (copy / "assets/models"));
}

TEST (only_the_last_backups_stay)
{
    Folder folder;
    const fs::path project = folder.path / "game", backups = folder.path / "backups";

    write (project / "project.json", "x");

    fs::path last;
    for (int i = 0; i < 8; ++i) last = make_backup (project, backups);

    CHECK (std::distance (fs::directory_iterator (backups), fs::directory_iterator ()) == std::ptrdiff_t(most_backups));
    CHECK (fs::exists (last));

    // Another game with the same name keeps its own.
    write (folder.path / "other/game/project.json", "y");
    make_backup (folder.path / "other/game", backups);

    CHECK (std::distance (fs::directory_iterator (backups), fs::directory_iterator ()) == std::ptrdiff_t(most_backups) + 1);
}
