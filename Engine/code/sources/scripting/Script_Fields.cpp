// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Script_Fields.hpp"

#include "../scene/Json_Archive.hpp"

#include "core/Log.hpp"

#include <algorithm>
#include <cmath>
#include <exception>

namespace engine
{

    namespace
    {

        /// Shows one value to the archive, and takes what the archive leaves in it.
        void visit (Archive & archive, const Script_Field & field, Script_Value & value)
        {
            using Kind = Script_Field::Kind;

            const char * const name = field.name.c_str ();

            switch (field.kind)
            {
                case Kind::toggle:
                {
                    bool flag = std::get< bool >(value);
                    archive.field (name, flag);
                    value = flag;
                    break;
                }

                case Kind::number:
                {
                    const float before = float(std::get< double >(value));
                    float       number = before;

                    if (field.max > field.min) archive.range (name, number, field.min, field.max);
                    else                       archive.field (name, number);

                    if (number != before) value = double(number);       // the double of the script stays
                    break;
                }

                case Kind::whole:
                {
                    int number = int(std::llround (std::get< double >(value)));
                    archive.field (name, number);
                    value = double(number);
                    break;
                }

                case Kind::text:
                {
                    archive.field (name, std::get< std::string >(value));
                    break;
                }

                case Kind::choice:
                {
                    std::vector< const char * > names;
                    for (const std::string & option : field.options) names.push_back (option.c_str ());

                    const auto found = std::ranges::find (field.options, std::get< std::string >(value));
                    int        index = found == field.options.end () ? -1 : int(found - field.options.begin ());

                    archive.choice (name, index, names);

                    if (index >= 0 && index < int(field.options.size ())) value = field.options[std::size_t(index)];
                    break;
                }

                case Kind::vec2:     archive.field (name, std::get< glm::vec2 >(value)); break;
                case Kind::vec3:     archive.field (name, std::get< glm::vec3 >(value)); break;
                case Kind::color:    archive.color (name, std::get< glm::vec3 >(value)); break;
                case Kind::rotation: archive.field (name, std::get< glm::quat >(value)); break;
                case Kind::points:   archive.field (name, std::get< std::vector< glm::vec3 > >(value)); break;
                case Kind::object:   archive.link  (name, std::get< Script_Link >(value).entity); break;
                case Kind::asset:    archive.asset (name, std::get< std::string >(value), field.asset); break;
            }
        }

    }

    void visit_safely (Archive & archive, const std::string & file, const Script_Field & field, Script_Value & value)
    {
        try
        {
            visit (archive, field, value);
        }
        catch (const std::exception & exception)
        {
            log_warning ("Script: %s: the value of '%s' is not of its kind (%s)", file.c_str (), field.name.c_str (), exception.what ());
        }
    }

    std::vector< Script_Slot > mix_slots (const std::vector< Script_Slot > & slots, const std::vector< Script_Field > & fields,
                                          Kept_Fields & kept, const std::string & file)
    {
        std::vector< Script_Slot > next;

        for (const Script_Field & field : fields)
        {
            Script_Slot slot { field, field.first };

            const auto old = std::ranges::find (slots, field.name, [] (const Script_Slot & each) -> const std::string & { return each.field.name; });

            if (old != slots.end () && old->field.kind == field.kind && old->value != old->field.first) slot.value = old->value;

            if (field.kind == Script_Field::Kind::choice && std::ranges::find (field.options, std::get< std::string >(slot.value)) == field.options.end ())
            {
                slot.value = field.first;
            }

            next.push_back (std::move(slot));
        }

        // What was kept while the file could not be read.
        if (kept.json != "{}")
        {
            const Json  values = Json::parse (kept.json);
            Json_Reader reader (values, nullptr, [&kept] (int place)
            {
                return place >= 0 && std::size_t(place) < kept.links.size () ? kept.links[std::size_t(place)] : null_entity;
            });

            for (Script_Slot & slot : next) visit_safely (reader, file, slot.field, slot.value);

            kept = {};
        }

        return next;
    }

}
