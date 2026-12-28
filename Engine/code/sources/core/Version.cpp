// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "core/Version.hpp"

#include <algorithm>
#include <charconv>
#include <tuple>

#ifndef GENESIS_VERSION
    #error "GENESIS_VERSION comes from props/Version.props"
#endif

namespace engine
{

    namespace
    {

        bool is_digit     (char letter) { return letter >= '0' && letter <= '9'; }
        bool is_of_a_part (char letter) { return is_digit (letter) || (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || letter == '-'; }
        bool is_number    (std::string_view text) { return !text.empty () && std::ranges::all_of (text, is_digit); }

        /// Takes what is before the next dot.
        std::string_view take_part (std::string_view & text)
        {
            const std::string_view part = text.substr (0, text.find ('.'));
            text.remove_prefix (std::min (text.size (), part.size () + 1));
            return part;
        }

        /// Of two parts of a preview: numbers by value and before words.
        std::strong_ordering compare_parts (std::string_view a, std::string_view b)
        {
            if (is_number (a) != is_number (b)) return is_number (a) ? std::strong_ordering::less : std::strong_ordering::greater;

            if (is_number (a) && a.size () != b.size ()) return a.size () <=> b.size ();

            return a.compare (b) <=> 0;
        }

    }

    std::optional< Version > Version::from_text (std::string_view text)
    {
        if (text.starts_with ('v')) text.remove_prefix (1);

        Version version;

        if (const auto dash = text.find ('-'); dash != std::string_view::npos)
        {
            version.preview = text.substr (dash + 1);
            text            = text.substr (0, dash);

            const std::string_view preview = version.preview;

            if (preview.empty () || preview.front () == '.' || preview.back () == '.' || preview.find ("..") != std::string_view::npos) return {};
            if (!std::ranges::all_of (preview, [] (char letter) { return is_of_a_part (letter) || letter == '.'; })) return {};
        }

        if (std::ranges::count (text, '.') != 2) return {};

        for (int * const number : { &version.major, &version.minor, &version.patch })
        {
            const std::string_view part = take_part (text);

            if (!is_number (part) || std::from_chars (part.data (), part.data () + part.size (), *number).ec != std::errc{}) return {};
        }

        return version;
    }

    std::string Version::to_text () const
    {
        return std::to_string (major) + '.' + std::to_string (minor) + '.' + std::to_string (patch) + (preview.empty () ? "" : "-" + preview);
    }

    std::strong_ordering Version::operator <=> (const Version & other) const
    {
        if (const auto order = std::tie (major, minor, patch) <=> std::tie (other.major, other.minor, other.patch); order != 0) return order;

        // A preview comes before its final version.
        if (preview.empty () || other.preview.empty ()) return preview.empty () <=> other.preview.empty ();

        std::string_view mine = preview, theirs = other.preview;

        while (!mine.empty () && !theirs.empty ())
        {
            if (const auto order = compare_parts (take_part (mine), take_part (theirs)); order != 0) return order;
        }

        return !mine.empty () <=> !theirs.empty ();
    }

    const Version & get_engine_version ()
    {
        static const Version version = Version::from_text (GENESIS_VERSION).value ();
        return version;
    }

    bool is_newer_than_engine (std::string_view text)
    {
        const std::optional< Version > version = Version::from_text (text);

        return version && *version > get_engine_version ();
    }

}
