// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Open_Choice.hpp"

#include <algorithm>

namespace engine::launcher
{

    namespace
    {

        const Engine_Ref * find_named (std::span< const Engine_Ref > engines, const std::string & name)
        {
            const auto found = std::ranges::find (engines, name, &Engine_Ref::name);

            return found == engines.end () ? nullptr : &*found;
        }

        /// Final versions before previews, and those before builds; the newer first.
        int rank (const Engine_Ref & engine) { return engine.is_build ? 0 : engine.version && engine.version->preview.empty () ? 2 : 1; }

        bool is_better (const Engine_Ref & a, const Engine_Ref & b) { return rank (a) != rank (b) ? rank (a) > rank (b) : a.version > b.version; }

    }

    const Engine_Ref * find_default (std::span< const Engine_Ref > engines, const std::string & chosen)
    {
        if (const Engine_Ref * const engine = find_named (engines, chosen)) return engine;

        const auto best = std::ranges::min_element (engines, is_better);

        return best == engines.end () ? nullptr : &*best;
    }

    std::string accept_text (const std::string & made_with, const std::string & engine) { return made_with + ">" + engine; }

    Open_Choice choose (const std::string & made_with, std::span< const Engine_Ref > engines, const std::string & default_engine,
                        const std::string & wanted, const std::string & accepted)
    {
        using Action = Open_Choice::Action;

        Open_Choice choice;
        choice.made_with = Version::from_text (made_with);

        const Engine_Ref * engine = find_named (engines, wanted);

        // Without one of the user: the same, or the highest patch of the same major.minor.
        if (!engine && choice.made_with)
        {
            for (const Engine_Ref & each : engines)
            {
                if (!each.version || each.version->major != choice.made_with->major || each.version->minor != choice.made_with->minor) continue;
                if (*each.version < *choice.made_with) continue;

                if (each.version == choice.made_with && !each.is_build) { engine = &each; break; }
                if (!engine || is_better (each, *engine)) engine = &each;
            }
        }

        // Then the oldest of the newer ones, and last the newest of the older ones.
        if (!engine && choice.made_with)
        {
            for (const Engine_Ref & each : engines)
            {
                if (each.version && *each.version > *choice.made_with && !each.is_build && (!engine || each.version < engine->version)) engine = &each;
            }
        }

        if (!engine) engine = find_default (engines, default_engine);
        if (!engine) return choice;

        choice.action = Action::open;
        choice.engine = engine->name;

        // Unknown on either side: nobody can tell, so a copy is kept.
        if (!choice.made_with || !engine->version) { choice.needs_copy = true; return choice; }

        const Version & made = *choice.made_with, & opens = *engine->version;

        const bool is_same_line = made.major == opens.major && made.minor == opens.minor;

        if (is_same_line && opens >= made) return choice;

        choice.needs_copy = true;

        if (accepted != accept_text (made.to_text (), engine->name)) choice.action = opens > made ? Action::ask_newer : Action::ask_older;

        return choice;
    }

}
