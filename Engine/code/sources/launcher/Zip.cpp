// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Zip.hpp"

#include "core/Platform.hpp"

#include <stb_image.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <memory>
#include <set>
#include <stdexcept>

namespace engine::launcher
{

    namespace
    {

        constexpr std::uint64_t most_of_one_file = 1ull << 30;
        constexpr std::size_t   longest_name     = 200;            // with the folder before it, a path of Windows

        [[noreturn]] void refuse (const std::string & why) { throw std::runtime_error ("Zip: " + why); }

        std::uint32_t read (std::span< const std::uint8_t > zip, std::uint64_t at, int count)
        {
            if (at > zip.size () || zip.size () - at < std::uint64_t(count)) refuse ("it is cut");

            std::uint32_t value = 0;
            for (int i = 0; i < count; ++i) value |= std::uint32_t(zip[std::size_t(at) + std::size_t(i)]) << (8 * i);

            return value;
        }

        /// Empty if it is not UTF-8.
        std::wstring to_wide (std::string_view text)
        {
            const int length = MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, text.data (), int(text.size ()), nullptr, 0);

            std::wstring wide (std::size_t(std::max (length, 0)), L'\0');
            MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, text.data (), int(text.size ()), wide.data (), length);

            return wide;
        }

        std::wstring lower (std::wstring text)
        {
            if (!text.empty ()) CharLowerBuffW (text.data (), DWORD(text.size ()));
            return text;
        }

        /// CON, NUL, COM1... are devices for Windows, also with an extension.
        bool is_device (std::wstring_view part)
        {
            std::wstring base = lower (std::wstring(part.substr (0, part.find (L'.'))));

            while (!base.empty () && base.back () == L' ') base.pop_back ();

            if (base == L"con" || base == L"prn" || base == L"aux" || base == L"nul" || base == L"conin$" || base == L"conout$") return true;

            return base.size () == 4 && (base.starts_with (L"com") || base.starts_with (L"lpt"))
                && ((base[3] >= L'0' && base[3] <= L'9') || base[3] == L'\x00B9' || base[3] == L'\x00B2' || base[3] == L'\x00B3');
        }

        /// A new file, on the disk when it returns. It fails if something has that name.
        void write_file (const std::filesystem::path & path, const void * data, std::size_t size)
        {
            const HANDLE file = CreateFileW (path.c_str (), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

            if (file == INVALID_HANDLE_VALUE) refuse (platform::to_utf8 (path) + " cannot be written");

            DWORD      written = 0;
            const bool done    = WriteFile (file, data, DWORD(size), &written, nullptr) && written == size && FlushFileBuffers (file);

            CloseHandle (file);

            if (!done) refuse (platform::to_utf8 (path) + " cannot be written");
        }

    }

    std::string find_name_problem (std::string_view name)
    {
        if (name.empty ())              return "an empty name";
        if (name.size () > longest_name) return "a name that is too long";

        std::wstring wide = to_wide (name);
        if (wide.empty ()) return "a name that is not UTF-8";

        std::ranges::replace (wide, L'\\', L'/');

        if (wide.back () == L'/') wide.pop_back ();                    // a folder

        for (std::size_t from = 0; from <= wide.size ();)
        {
            const std::size_t       to   = std::min (wide.find (L'/', from), wide.size ());
            const std::wstring_view part = std::wstring_view(wide).substr (from, to - from);

            if (part.empty ())                               return "an absolute name or an empty part";
            if (part.back () == L'.' || part.back () == L' ') return "\"..\", or a part that ends with a dot or a space";
            if (is_device (part))                            return "a name that Windows reserves";

            for (const wchar_t letter : part)
            {
                if (letter < 32 || std::wstring_view(L"<>:\"|?*").find (letter) != std::wstring_view::npos) return "a letter that a file cannot have";
            }

            from = to + 1;
        }

        return {};
    }

    std::vector< Zip_Entry > read_entries (std::span< const std::uint8_t > zip, const Zip_Limits & limits)
    {
        // The end of the list is the last thing, but for a comment of up to 64 KB.
        constexpr std::size_t end_size = 22;

        if (zip.size () < end_size) refuse ("it is cut");

        std::size_t end = zip.size () - end_size;

        for (;; --end)
        {
            if (read (zip, end, 4) == 0x06054b50 && end + end_size + read (zip, end + 20, 2) == zip.size ()) break;
            if (end == 0 || zip.size () - end > end_size + 0xFFFF) refuse ("it is cut");
        }

        const std::uint32_t count = read (zip, end + 10, 2), list_size = read (zip, end + 12, 4), list_at = read (zip, end + 16, 4);

        if (read (zip, end + 4, 4) != 0 || count != read (zip, end + 8, 2)) refuse ("it has several parts");
        if (std::uint64_t(list_at) + list_size != end)                      refuse ("its list is not where it says");
        if (count == 0xFFFF || count > limits.files)                        refuse ("it has too many files");

        std::vector< Zip_Entry >  entries;
        std::set< std::wstring >  files, folders;
        std::string               top;
        std::uint64_t             total = 0, at = list_at;

        for (std::uint32_t i = 0; i < count; ++i)
        {
            if (read (zip, at, 4) != 0x02014b50) refuse ("its list is broken");

            const std::uint32_t host      = read (zip, at + 4, 2) >> 8, flags = read (zip, at + 8, 2), method = read (zip, at + 10, 2);
            const std::uint32_t name_size = read (zip, at + 28, 2), attributes = read (zip, at + 38, 4), local = read (zip, at + 42, 4);

            Zip_Entry entry;
            entry.crc         = read (zip, at + 16, 4);
            entry.packed      = read (zip, at + 20, 4);
            entry.size        = read (zip, at + 24, 4);
            entry.is_deflated = method == 8;

            if (flags & 1)                                                        refuse ("it is encrypted");
            if (method != 0 && method != 8)                                       refuse ("it is packed in an unknown way");
            if ((attributes & 0x400) || (host == 3 && (attributes >> 16 & 0xF000) == 0xA000)) refuse ("it has a link");

            read (zip, at + 46 + name_size, 0);                                   // the name is there
            entry.name.assign (reinterpret_cast< const char * >(zip.data ()) + at + 46, name_size);

            if (const std::string problem = find_name_problem (entry.name); !problem.empty ()) refuse ("it has " + problem);

            std::ranges::replace (entry.name, '\\', '/');                         // PowerShell 5.1 writes them

            at += 46ull + name_size + read (zip, at + 30, 2) + read (zip, at + 32, 2);

            // Its bytes, after its own header and before the list.
            if (read (zip, local, 4) != 0x04034b50) refuse ("a file is not where the list says");

            entry.offset = std::uint64_t(local) + 30 + read (zip, local + 26, 2) + read (zip, local + 28, 2);

            if (entry.offset + entry.packed > list_at)                              refuse ("it is cut");
            if (!entry.is_deflated && entry.packed != entry.size)                   refuse ("a size is false");
            if (entry.size > most_of_one_file || (total += entry.size) > limits.bytes) refuse ("it is too big once unpacked");

            // Everything hangs from one folder.
            const std::size_t slash = entry.name.find ('/');

            if (slash == std::string::npos)                          refuse ("it has a file outside its folder");
            if (top.empty ()) top = entry.name.substr (0, slash + 1);
            if (entry.name.compare (0, slash + 1, top) != 0)         refuse ("it has more than one folder at the top");

            // Repeated names, and a file that is also a folder: with any case.
            std::wstring key = lower (to_wide (entry.name));

            if (entry.is_folder ())
            {
                if (entry.size != 0) refuse ("a folder has bytes");
                key.pop_back ();
                folders.insert (key);
            }
            else if (!files.insert (key).second) refuse ("it has a name twice");

            for (std::size_t cut = key.rfind (L'/'); cut != std::wstring::npos; cut = key.rfind (L'/'))
            {
                key.resize (cut);
                folders.insert (key);
            }

            entries.push_back (std::move(entry));
        }

        for (const std::wstring & file : files) if (folders.contains (file)) refuse ("a file is also a folder");

        return entries;
    }

    std::uint32_t compute_crc32 (std::span< const std::uint8_t > bytes, std::uint32_t before)
    {
        static const std::array< std::uint32_t, 256 > table = []
        {
            std::array< std::uint32_t, 256 > values {};

            for (std::uint32_t i = 0; i < 256; ++i)
            {
                std::uint32_t value = i;
                for (int bit = 0; bit < 8; ++bit) value = (value >> 1) ^ (value & 1 ? 0xEDB88320u : 0u);
                values[i] = value;
            }

            return values;
        } ();

        std::uint32_t crc = ~before;
        for (const std::uint8_t byte : bytes) crc = table[(crc ^ byte) & 0xFF] ^ (crc >> 8);

        return ~crc;
    }

    std::vector< File_Info > extract (std::span< const std::uint8_t > zip, const std::filesystem::path & folder,
                                      const std::function< void (std::uint64_t , std::uint64_t) > & progress, std::stop_token stop)
    {
        const std::vector< Zip_Entry > entries = read_entries (zip);       // all the names, before the first file

        std::uint64_t total = 0, done = 0;
        for (const Zip_Entry & entry : entries) total += entry.size;

        std::vector< File_Info > files;
        std::vector< char >      unpacked;

        for (const Zip_Entry & entry : entries)
        {
            if (progress) progress (done, total);
            if (stop.stop_requested ()) throw Cancelled{};

            const std::string           name = entry.name.substr (entry.name.find ('/') + 1);
            const std::filesystem::path path = folder / platform::from_utf8 (name);

            if (entry.is_folder ()) { std::filesystem::create_directories (path); continue; }

            const char * packed = reinterpret_cast< const char * >(zip.data ()) + entry.offset;
            const char * data   = packed;

            if (entry.is_deflated)
            {
                // Of the size that it says: a false one fails instead of growing.
                unpacked.resize (std::size_t(entry.size) + 1);

                const int got = stbi_zlib_decode_noheader_buffer (unpacked.data (), int(entry.size), packed, int(entry.packed));

                if (got < 0 || std::uint64_t(got) != entry.size) refuse (name + " is damaged or its size is false");

                data = unpacked.data ();
            }

            const std::span bytes (reinterpret_cast< const std::uint8_t * >(data), std::size_t(entry.size));

            if (compute_crc32 (bytes) != entry.crc) refuse (name + " is damaged");

            std::filesystem::create_directories (path.parent_path ());
            write_file (path, data, bytes.size ());

            files.push_back ({ name, entry.size, entry.crc });
            done += entry.size;
        }

        if (progress) progress (total, total);

        return files;
    }

}
