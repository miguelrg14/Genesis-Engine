// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "editor/Theme.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vector_relational.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace engine
{

    namespace
    {

        glm::vec3 hex (std::uint32_t color)
        {
            return glm::vec3(float(color >> 16 & 255u), float(color >> 8 & 255u), float(color & 255u)) / 255.f;
        }

        /// As it is after being written in the file, so that a saved theme is the one that was checked.
        glm::vec3 rounded (const glm::vec3 & color) { return glm::floor (glm::clamp (color, 0.f, 1.f) * 255.f + 0.5f) / 255.f; }

        constexpr std::size_t light_theme = 1;              // Pearl, in get_themes

        float to_linear (float value) { return value <= 0.04045f ? value / 12.92f : std::pow ((value + 0.055f) / 1.055f, 2.4f); }

        float to_screen (float value)
        {
            value = std::clamp (value, 0.f, 1.f);
            return value <= 0.0031308f ? 12.92f * value : 1.055f * std::pow (value, 1.f / 2.4f) - 0.055f;
        }

        /// How light a colour looks (x), from green to red (y) and from blue to yellow (z).
        glm::vec3 to_oklab (const glm::vec3 & color)
        {
            const float r = to_linear (color.r), g = to_linear (color.g), b = to_linear (color.b);

            const float l = std::cbrt (0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
            const float m = std::cbrt (0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
            const float s = std::cbrt (0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);

            return
            {
                0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
                1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
                0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s,
            };
        }

        /// The other way round, in light and without cutting what the screen cannot show.
        glm::vec3 oklab_to_linear (const glm::vec3 & lab)
        {
            const auto cube = [] (float value) { return value * value * value; };

            const float l = cube (lab.x + 0.3963377774f * lab.y + 0.2158037573f * lab.z);
            const float m = cube (lab.x - 0.1055613458f * lab.y - 0.0638541728f * lab.z);
            const float s = cube (lab.x - 0.0894841775f * lab.y - 1.2914855480f * lab.z);

            return
            {
                 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
                -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
                -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s
            };
        }

        glm::vec3 oklab_to_screen (const glm::vec3 & lab)
        {
            const glm::vec3 linear = oklab_to_linear (lab);

            return { to_screen (linear.r), to_screen (linear.g), to_screen (linear.b) };
        }

        /// Amount of light, as the eye sees it.
        float luminance (const glm::vec3 & color)
        {
            return 0.2126f * to_linear (color.r) + 0.7152f * to_linear (color.g) + 0.0722f * to_linear (color.b);
        }

        /// A colour by how light it looks (0 to 1), how strong it is and its angle of hue (OKLCH).
        /// What the screen cannot show loses strength until it can.
        glm::vec3 from_oklch (float lightness, float chroma, float degrees)
        {
            const float angle = glm::radians (degrees);

            for (;;)
            {
                const glm::vec3 lab (lightness, chroma * std::cos (angle), chroma * std::sin (angle));
                const glm::vec3 linear = oklab_to_linear (lab);

                const bool fits = glm::all (glm::greaterThanEqual (linear, glm::vec3(-0.001f))) && glm::all (glm::lessThanEqual (linear, glm::vec3(1.001f)));

                if (fits || chroma < 0.002f) return oklab_to_screen (lab);

                chroma -= 0.002f;
            }
        }

        /// The angle of hue of a colour in OKLab.
        float hue_angle (const glm::vec3 & color)
        {
            const glm::vec3 lab = to_oklab (color);

            return glm::degrees (std::atan2 (lab.z, lab.y));
        }

        /// The eight tints for a theme around a colour: each keeps its own hue, pulled a little
        /// towards that one. A grey colour leaves them where they are and softer.
        std::array< glm::vec3, tint_count > make_tints (float hue, float saturation, bool light)
        {
            constexpr float hues[tint_count] { 20.f, 55.f, 92.f, 150.f, 195.f, 255.f, 300.f, 350.f };

            std::array< glm::vec3, tint_count > tints;

            for (std::size_t i = 0; i < tint_count; ++i)
            {
                const float away  = std::remainder (hue - hues[i], 360.f);                      // the short way round
                // Over white, a yellow dark enough to be seen looks olive: it is a gold, nearer to orange.
                const bool  gold  = light && i == 2;
                const float angle = (gold ? 74.f : hues[i]) + std::clamp (away * 0.15f, -14.f, 14.f) * saturation * (gold ? 0.3f : 1.f);

                const float lightness = light ? (i == 2 ? 0.63f : 0.54f) : (i == 2 ? 0.86f : 0.76f);
                const float chroma    = (light ? 0.13f : 0.11f) + (light ? 0.07f : 0.06f) * saturation;

                tints[i] = rounded (from_oklch (lightness, chroma, angle));
            }

            return tints;
        }

        constexpr const char * tint_names[tint_count] { "red", "orange", "yellow", "green", "teal", "blue", "violet", "pink" };

        const glm::vec3 white (1.f), black (0.f);

        std::string to_hex (const glm::vec3 & color)
        {
            const glm::vec3 value = rounded (color) * 255.f;

            char text[8];
            std::snprintf (text, sizeof(text), "#%02X%02X%02X", int(value.r + 0.5f), int(value.g + 0.5f), int(value.b + 0.5f));
            return text;
        }

        glm::vec3 from_hex (const nlohmann::json & value)
        {
            const std::string text = value.is_string () ? value.get< std::string > () : std::string();

            if (text.size () != 7 || text[0] != '#' || text.find_first_not_of ("0123456789abcdefABCDEF", 1) != std::string::npos)
            {
                throw std::runtime_error ("A colour of the theme is not written as #RRGGBB: " + value.dump ());
            }

            return hex (std::uint32_t(std::stoul (text.substr (1), nullptr, 16)));
        }

        /// `hue` goes from 0 to 1 around the wheel.
        glm::vec3 from_hsv (float hue, float saturation, float value)
        {
            const float turn = (hue - std::floor (hue)) * 6.f;

            const auto channel = [&] (float shift)
            {
                const float place = std::fmod (turn + shift, 6.f);
                return value - value * saturation * std::clamp (std::min (place, 4.f - place), 0.f, 1.f);
            };

            return { channel (5.f), channel (3.f), channel (1.f) };
        }

        glm::vec2 hue_and_saturation (const glm::vec3 & color)
        {
            const float high = std::max ({ color.r, color.g, color.b }), low = std::min ({ color.r, color.g, color.b }), range = high - low;

            if (range < 0.001f) return { 0.f, 0.f };

            const float turn = high == color.r ? (color.g - color.b) / range : high == color.g ? (color.b - color.r) / range + 2.f : (color.r - color.g) / range + 4.f;

            return { turn / 6.f, range / high };
        }

        /// A step of 2 % of every channel towards another colour. It is never lost when rounding.
        void move_towards (glm::vec3 & color, const glm::vec3 & target) { color = rounded (color + glm::clamp (target - color, -0.02f, 0.02f)); }

        template< typename Enough >
        void move_until (glm::vec3 & color, const glm::vec3 & target, Enough enough)
        {
            for (int step = 0; step < 50 && !enough (); ++step) move_towards (color, target);
        }

        float contrast_over (const glm::vec3 & color) { return compute_contrast (choose_text_color (color), color); }

        float closest_tints (const Theme & theme)
        {
            float closest = 10.f;

            for (std::size_t a = 0; a < tint_count; ++a)
            {
                for (std::size_t b = a + 1; b < tint_count; ++b) closest = std::min (closest, glm::distance (theme.tints[a], theme.tints[b]));
            }

            return closest;
        }

    }

    namespace
    {

        Fill paint_of (const glm::vec3 & base, Press press)
        {
            const glm::vec3 lab    = to_oklab (base);
            const float     chroma = glm::length (glm::vec2(lab.y, lab.z)), hue = glm::degrees (std::atan2 (lab.z, lab.y));
            const bool      pale   = choose_text_color (base) == glm::vec3(1.f);
            const glm::vec3 front  = pale ? glm::vec3(1.f) : from_oklch (0.17f, 0.04f, hue);

            const auto lit = [&] (float by) { return from_oklch (std::clamp (lab.x + by, 0.f, 1.f), chroma, hue); };

            const float top = pale ? 0.f : 0.035f, bottom = pale ? -0.055f : -0.05f;

            // A colour of the user with little room for the text stays flat.
            if (compute_contrast (front, lit (top)) < 4.5f || compute_contrast (front, lit (bottom)) < 4.5f) return { base, base, choose_text_color (base) };

            const float change = press == Press::held ? -0.07f : press == Press::hovered ? (pale ? -0.03f : 0.03f) : 0.f;

            return { lit (top + change), lit (bottom + change), front };
        }

    }

    Fill filled (const Theme & theme, Tint tint, Press press)
    {
        // Over white, yellow and orange dark enough to be seen are brown: their fills are lighter, with dark ink.
        if (theme.is_light () && tint == Tint::yellow) return paint_of (from_oklch (0.84f, 0.165f, 84.f), press);
        if (theme.is_light () && tint == Tint::orange) return paint_of (from_oklch (0.76f, 0.165f, 58.f), press);

        return paint_of (theme.get (tint), press);
    }

    Fill destroying (const Theme & theme, Press press)
    {
        const glm::vec3 lab    = to_oklab (theme.get (Tint::red));
        const float     chroma = glm::length (glm::vec2(lab.y, lab.z)), hue = glm::degrees (std::atan2 (lab.z, lab.y));

        glm::vec3 red = theme.get (Tint::red);

        for (float lightness = lab.x; lightness > 0.2f && compute_contrast (glm::vec3(1.f), red) < 4.6f; lightness -= 0.005f) red = from_oklch (lightness, chroma, hue);

        return paint_of (red, press);
    }

    glm::vec3 chosen_ground (const Theme & theme, Tint tint, bool hovered)
    {
        const float amount = (theme.is_light () ? 0.20f : 0.38f) + (hovered ? 0.06f : 0.f);

        return tone_over (theme, theme.get (tint), theme.window, amount);
    }

    glm::vec3 Theme::along_gradient (float place) const
    {
        if (gradient.size () < 2) return gradient.empty () ? accent : gradient.front ();

        const float       scaled = std::clamp (place, 0.f, 1.f) * float(gradient.size () - 1);
        const std::size_t first  = std::min (std::size_t(scaled), gradient.size () - 2);

        return mix_colors (gradient[first], gradient[first + 1], scaled - float(first));
    }

    bool Theme::is_light () const { return luminance (window) > 0.4f; }

    const std::vector< Theme > & get_themes ()
    {
        // Every theme has its own tints, made to go with its surfaces. They keep their order and
        // their meaning: red, orange, yellow, green, teal, blue, violet, pink. Chosen in OKLCH,
        // so that inside a theme none of them shines more than the others (yellow, a bit).
        static const std::vector< Theme > themes
        {
            // name, deep, window, raised, text, dim, accent
            // gradient
            // tints
            { "Reef", hex (0x0A0B14), hex (0x141624), hex (0x272B42), hex (0xF4F4FB), hex (0xA6AAC6), hex (0xFF6FB5),
              { hex (0xFFB30F), hex (0xFF6A3D), hex (0xFF2457), hex (0xEB3FC4), hex (0x8A3FE0), hex (0x2F5BE8), hex (0x0FA9D6), hex (0x0CCB86) },
              { hex (0xFF5C74), hex (0xFF9140), hex (0xFFCC33), hex (0x2FD680), hex (0x1FD0CC), hex (0x4FA6FF), hex (0xA886FF), hex (0xF56FD2) } },

            { "Pearl", hex (0xE6E8F4), hex (0xFBFBFE), hex (0xE9EBF7), hex (0x1D1B33), hex (0x5E6080), hex (0xC81E78),
              { hex (0xFFC247), hex (0xFF8A66), hex (0xFF5C86), hex (0xF070D2), hex (0xA877F0), hex (0x5E86F5), hex (0x33BEE4), hex (0x35D9A0) },
              { hex (0xD3123F), hex (0xB94C00), hex (0xB47800), hex (0x00803F), hex (0x007A82), hex (0x1F63DB), hex (0x7A3FD6), hex (0xBF1F96) } },

            { "Genesis", hex (0x0B071C), hex (0x17122E), hex (0x2F2556), hex (0xF2EFFE), hex (0xADA5D6), hex (0x9E80FF),
              { hex (0x3A2BD6), hex (0x7A2BE8), hex (0xC42BC4), hex (0xF0307F), hex (0xFF6A4D), hex (0xFFA83D) },
              { hex (0xFE677E), hex (0xFE9C53), hex (0xFAD03E), hex (0x56DC85), hex (0x16D9D4), hex (0x67AAFF), hex (0xB18BFF), hex (0xFC76CD) } },

            { "Lagoon", hex (0x030E14), hex (0x081B24), hex (0x153542), hex (0xECF8FA), hex (0x96B7C3), hex (0x25E0CF),
              { hex (0x0A3FB0), hex (0x0A78EA), hex (0x00B2E8), hex (0x0FD8C6), hex (0x7FEFB4), hex (0xFFD98A), hex (0xFF9E7D) },
              { hex (0xFE6B68), hex (0xFE9A42), hex (0xFDD343), hex (0x59DC7F), hex (0x1FE1D2), hex (0x48ADFE), hex (0x9F91FD), hex (0xFF7CBF) } },

            { "Aurora", hex (0x020607), hex (0x061212), hex (0x132B2A), hex (0xF1F9F5), hex (0x9BB5AD), hex (0x46F29B),
              { hex (0xC6FF6E), hex (0x3BF59A), hex (0x06C9B4), hex (0x1C7FE0), hex (0x5A45EE), hex (0xA83BF0), hex (0xF24FC4) },
              { hex (0xFF5C87), hex (0xFF985B), hex (0xF5DB2B), hex (0x39EF84), hex (0x2AE1EA), hex (0x679CFF), hex (0xB77BFE), hex (0xF569DC) } },

            { "Ember", hex (0x110909), hex (0x221516), hex (0x442B2C), hex (0xFCF4F0), hex (0xC8ABA7), hex (0xFF8A3C),
              { hex (0x5B1038), hex (0xB0123C), hex (0xF0302A), hex (0xFF6A1E), hex (0xFFA526), hex (0xFFE07A) },
              { hex (0xFE4C4C), hex (0xFE9045), hex (0xFFCE59), hex (0x6FD675), hex (0x4DD2CB), hex (0x61A6F8), hex (0xBF7FEC), hex (0xFF70AF) } },

            { "Jungle", hex (0x0A140E), hex (0x15251B), hex (0x284130), hex (0xF5F8EE), hex (0xA8BEAA), hex (0xC4E63F),
              { hex (0x00595A), hex (0x008F57), hex (0x4DB935), hex (0xB4DC2C), hex (0xFFD836), hex (0xFF9A4A), hex (0xFF5F7E) },
              { hex (0xFD5F52), hex (0xFF9D36), hex (0xFBDA1B), hex (0x5EDE5B), hex (0x43D9BE), hex (0x4BB3F5), hex (0xB38AF5), hex (0xFE78B0) } },

            { "Candy", hex (0xFADFE4), hex (0xFEFAF9), hex (0xFCE8EC), hex (0x3E132A), hex (0x825269), hex (0x8636D9),
              { hex (0xFF86BE), hex (0xFFA9A0), hex (0xFFDC86), hex (0xA6EBBE), hex (0x8CD6FA), hex (0xC0A4FF) },
              { hex (0xD61935), hex (0xB95100), hex (0xB47802), hex (0x028146), hex (0x007D80), hex (0x006BD0), hex (0x8738D4), hex (0xCC1888) } },

            { "Studio", hex (0x0E0F17), hex (0x1A1D27), hex (0x303649), hex (0xF1F3F8), hex (0xA5ACBF), hex (0x58BAF5),
              { hex (0x3B3A63), hex (0x415D9F), hex (0x3F8FD0), hex (0x49C1EA) },
              { hex (0xEB8182), hex (0xECA56F), hex (0xEBD47D), hex (0x7ED09C), hex (0x77CFCF), hex (0x76AFEE), hex (0xAD9AE6), hex (0xE792BE) } },
        };

        return themes;
    }

    glm::vec3 mix_colors (const glm::vec3 & a, const glm::vec3 & b, float amount)
    {
        if (amount <= 0.f) return a;
        if (amount >= 1.f) return b;

        const glm::vec3 first = to_oklab (a), second = to_oklab (b);

        glm::vec3 mixed = glm::mix (first, second, amount);

        // The straight line between two hues passes near grey: it is given back the strength of both.
        const float wanted  = glm::mix (glm::length (glm::vec2(first.y, first.z)), glm::length (glm::vec2(second.y, second.z)), amount);
        const float present = glm::length (glm::vec2(mixed.y, mixed.z));

        if (present > 1e-4f)
        {
            const float more = std::min (wanted / present, 1.5f);

            mixed.y *= more;
            mixed.z *= more;
        }

        return oklab_to_screen (mixed);
    }

    glm::vec3 tone_over (const Theme & theme, const glm::vec3 & color, const glm::vec3 & ground, float amount)
    {
        if (amount <= 0.f) return ground;
        if (amount >= 1.f) return color;

        // Over white, the deep gold that yellow has to be to be seen looks khaki when it is faint: the
        // faint one is a lighter gold. The same, less, for orange.
        if (theme.is_light ())
        {
            const glm::vec3 over = to_oklab (color);

            const float hue    = glm::degrees (std::atan2 (over.z, over.y));
            const float chroma = glm::length (glm::vec2(over.y, over.z));
            const bool  warm   = hue > 40.f && hue < 125.f && chroma > 0.05f && over.x < 0.76f;

            return glm::mix (ground, warm ? from_oklch (0.76f, chroma * 1.3f, std::min (hue, 75.f)) : color, amount);
        }

        // A dim orange is brown and a dim yellow is olive, however they are mixed: a dark surface is lit, not tinted.
        const glm::vec3 lit = glm::mix (ground, theme.raised, std::min (amount / 0.3f, 1.f));

        return glm::mix (lit, theme.text, std::max (amount - 0.3f, 0.f) * 0.5f);
    }

    Tint next_tint (Tint tint) { return Tint((std::size_t(tint) + 1) % tint_count); }

    Tint fading_into (Tint tint) { return tint == Tint::yellow ? Tint::red : next_tint (tint); }

    glm::vec3 slider_end (const Theme & theme, Tint tint) { return mix_colors (theme.get (tint), theme.get (fading_into (tint)), 0.55f); }

    glm::vec3 tint_over_scene (const Theme & theme, Tint tint)
    {
        // The pill lets some of the scene through: the worst is a white one.
        const glm::vec3 behind = glm::mix (glm::vec3(1.f), scene_label_color, scene_label_opacity);

        glm::vec3 color = theme.get (tint);

        for (int step = 1; step <= 20 && compute_contrast (color, behind) < 3.f; ++step)
        {
            color = mix_colors (theme.get (tint), glm::vec3(1.f), float(step) / 20.f);
        }

        return color;
    }

    float contrast_on_glass (const Theme & theme)
    {
        float worst = 21.f;

        // Whatever the shader can draw: any colour of the gradient, darkened up to its square and
        // lightened up to half way to white.
        for (int i = 0; i <= 16; ++i)
        {
            const glm::vec3 color = theme.along_gradient (float(i) / 16.f);

            for (const glm::vec3 & dark : { color, color * color })
            {
                for (const float light : { 0.f, 0.5f })
                {
                    const glm::vec3 glass = glm::mix (glm::mix (dark, glm::vec3(1.f), light), theme.deep, glass_opacity);

                    worst = std::min (worst, compute_contrast (theme.text, glass));
                }
            }
        }

        return worst;
    }

    float compute_contrast (const glm::vec3 & a, const glm::vec3 & b)
    {
        const float light = luminance (a), other = luminance (b);

        return (std::max (light, other) + 0.05f) / (std::min (light, other) + 0.05f);
    }

    glm::vec3 choose_text_color (const glm::vec3 & background)
    {
        const glm::vec3 dark (0.06f, 0.04f, 0.10f), light (1.f);

        return compute_contrast (background, light) >= compute_contrast (background, dark) ? light : dark;
    }

    // ------------------------------------------------------------------------
    // Themes of the user

    std::string to_text (const Theme & theme)
    {
        nlohmann::ordered_json file
        {
            { "name",   theme.name            },
            { "deep",   to_hex (theme.deep)   },
            { "window", to_hex (theme.window) },
            { "raised", to_hex (theme.raised) },
            { "text",   to_hex (theme.text)   },
            { "dim",    to_hex (theme.dim)    },
            { "accent", to_hex (theme.accent) },
        };

        for (const glm::vec3 & color : theme.gradient) file["gradient"].push_back (to_hex (color));

        for (std::size_t i = 0; i < tint_count; ++i) file["tints"][tint_names[i]] = to_hex (theme.tints[i]);

        return file.dump (4, ' ', false, nlohmann::ordered_json::error_handler_t::replace);
    }

    Theme theme_from_text (const std::string & text)
    {
        const nlohmann::json file = nlohmann::json::parse (text);

        if (!file.is_object ()) throw std::runtime_error ("The theme is not an object");

        const bool light = file.contains ("window") && Theme{ {}, {}, from_hex (file["window"]), {}, {}, {}, {}, {}, {} }.is_light ();

        Theme theme = get_themes ()[light ? light_theme : 0];   // Pearl or Reef

        theme.name = file.contains ("name") && file["name"].is_string () ? file["name"].get< std::string > () : "";

        if (theme.name.empty ()) theme.name = "Theme";

        const auto read = [] (const nlohmann::json & object, const char * name, glm::vec3 & color)
        {
            if (object.contains (name)) color = from_hex (object[name]);
        };

        read (file, "deep",   theme.deep);
        read (file, "window", theme.window);
        read (file, "raised", theme.raised);
        read (file, "text",   theme.text);
        read (file, "dim",    theme.dim);
        read (file, "accent", theme.accent);

        if (file.contains ("gradient"))
        {
            const nlohmann::json & gradient = file["gradient"];

            if (!gradient.is_array ()) throw std::runtime_error ("The gradient of the theme is a list of colours");
            if (gradient.size () > most_stops) throw std::runtime_error ("The gradient of the theme has eight colours at most");

            std::vector< glm::vec3 > colors;

            for (const nlohmann::json & value : gradient) colors.push_back (from_hex (value));

            // One colour is not a gradient: the one of the theme under it stays.
            if (colors.size () > 1) theme.gradient = std::move(colors);
        }

        if (file.contains ("tints"))
        {
            if (!file["tints"].is_object ()) throw std::runtime_error ("The tints of the theme are colours by name");

            for (std::size_t i = 0; i < tint_count; ++i) read (file["tints"], tint_names[i], theme.tints[i]);
        }

        return theme;
    }

    std::vector< Theme_Problem > find_problems (const Theme & theme)
    {
        std::vector< Theme_Problem > problems;

        const auto need = [&problems] (float contrast, float needed, std::string text)
        {
            if (contrast < needed) problems.push_back ({ std::move(text), contrast, needed });
        };

        need (compute_contrast (theme.text,   theme.window), 7.f,  "The text is hard to read on the windows");
        need (compute_contrast (theme.text,   theme.raised), 4.5f, "The text is hard to read on buttons and fields");
        need (compute_contrast (theme.dim,    theme.window), 4.5f, "The soft text is hard to read on the windows");
        need (compute_contrast (theme.accent, theme.window), 3.f,  "What is selected would not be seen: the accent is like the windows");

        for (std::size_t i = 0; i < tint_count; ++i)
        {
            const std::string name = tint_names[i];

            need (compute_contrast (theme.tints[i], theme.window), 3.f,  "The " + name + " icons are hard to see on the windows");
            need (contrast_over (theme.tints[i]),                  4.5f, "The text on the " + name + " buttons is hard to read");
        }

        need (contrast_on_glass  (theme), 4.5f, "The menus are hard to read over the paint");

        // Not a contrast: how far the two most alike are.
        if (const float closest = closest_tints (theme); closest <= 0.1f) problems.push_back ({ "Two of the tints are almost the same colour", closest, 0.1f });

        return problems;
    }

    Theme make_theme (const std::string & name, const glm::vec3 & color, bool light)
    {
        const glm::vec2 base = hue_and_saturation (color);
        const float     hue  = base.x;
        const glm::vec3 pure = from_hsv (hue, base.y, 1.f);

        const auto mixed = [&pure] (const glm::vec3 & ground, float amount) { return rounded (glm::mix (ground, pure, amount)); };

        Theme theme;

        theme.name   = name;
        theme.deep   = light ? mixed ({ 0.93f, 0.93f, 0.95f }, 0.16f) : mixed ({ 0.030f, 0.030f, 0.045f }, 0.05f);
        theme.window = light ? mixed ({ 0.99f, 0.99f, 1.00f }, 0.04f) : mixed ({ 0.070f, 0.070f, 0.095f }, 0.08f);
        theme.raised = light ? mixed ({ 0.95f, 0.95f, 0.96f }, 0.13f) : mixed ({ 0.140f, 0.140f, 0.185f }, 0.18f);
        theme.text   = light ? mixed ({ 0.13f, 0.09f, 0.17f }, 0.12f) : mixed ({ 0.950f, 0.950f, 0.970f }, 0.06f);
        theme.dim    = rounded (glm::mix (theme.text, theme.window, 0.35f));
        theme.accent = rounded (color);
        theme.tints  = make_tints (hue_angle (rounded (color)), base.y, light);

        const float saturation = base.y * (light ? 0.55f : 0.8f), value = light ? 1.f : 0.72f;

        for (int i = 0; i < 5; ++i)
        {
            theme.gradient.push_back (rounded (from_hsv (hue + float(i - 2) * 25.f / 360.f, saturation, value)));
        }

        return fix_contrast (theme);
    }

    Theme fix_contrast (Theme theme)
    {
        if (find_problems (theme).empty ()) return theme;

        for (glm::vec3 * each : { &theme.deep, &theme.window, &theme.raised, &theme.text, &theme.dim, &theme.accent }) *each = rounded (*each);
        for (glm::vec3 & each : theme.gradient) each = rounded (each);
        for (glm::vec3 & each : theme.tints)    each = rounded (each);

        // The end of the scale where the text goes: white on a dark window, black on a light one.

        const bool      dark = compute_contrast (white, theme.window) >= compute_contrast (black, theme.window);
        const glm::vec3 end  = dark ? white : black, far = dark ? black : white;

        const auto text_can = [&end] (const glm::vec3 & background, float needed) { return compute_contrast (end, background) >= needed; };

        // With a window in the middle of the scale no text could be read: the backgrounds move away.

        for (int step = 0; step < 50 && !text_can (theme.window, 7.2f); ++step)
        {
            move_towards (theme.deep,   far);
            move_towards (theme.window, far);
            move_towards (theme.raised, far);
        }

        move_until (theme.raised, far, [&] { return text_can (theme.raised, 4.6f); });
        move_until (theme.text,   end, [&] { return compute_contrast (theme.text, theme.window) >= 7.f && compute_contrast (theme.text, theme.raised) >= 4.5f; });
        move_until (theme.dim,    end, [&] { return compute_contrast (theme.dim,    theme.window) >= 4.5f; });
        move_until (theme.accent, end, [&] { return compute_contrast (theme.accent, theme.window) >= 3.f; });

        for (glm::vec3 & tint : theme.tints)
        {
            move_until (tint, end, [&] { return compute_contrast (tint, theme.window) >= 3.f && contrast_over (tint) >= 4.5f; });
        }

        // Over the paint the text is read when what is under it goes away from it.

        for (int step = 0; step < 50 && contrast_on_glass (theme) < 4.5f; ++step)
        {
            move_towards (theme.deep,   far);
            move_towards (theme.raised, far);
            move_towards (theme.text,   end);
        }

        // What could not be fixed by moving colours comes from a theme that is known to be right.

        if (find_problems (theme).empty ()) return theme;

        theme.tints = get_themes ()[dark ? 0 : light_theme].tints;

        if (find_problems (theme).empty ()) return theme;

        Theme known = get_themes ()[dark ? 0 : light_theme];
        known.name  = theme.name;
        return known;
    }

}
