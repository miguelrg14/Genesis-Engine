// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace engine
{

    /// `major.minor.patch[-preview]`, in the order of semver.
    struct Version
    {
        int         major = 0;
        int         minor = 0;
        int         patch = 0;
        std::string preview;                                // "rc.1"; empty in a final version

        /// With or without a 'v' before. Nothing if it is anything else: it can become the name of a folder.
        static std::optional< Version > from_text (std::string_view text);

        std::string to_text () const;

        bool operator == (const Version & ) const = default;

        std::strong_ordering operator <=> (const Version & other) const;
    };

    /// The one of this build, from props/Version.props.
    const Version & get_engine_version ();

    /// Whether what says it was made with that version comes from a newer engine than this one.
    bool is_newer_than_engine (std::string_view version);

}
