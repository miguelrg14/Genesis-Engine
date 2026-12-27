// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace engine
{

    /// The colours that tell things apart in the editor: every panel, kind of component and kind
    /// of asset has one of these, the same everywhere. Each theme gives them its own tone.
    enum class Tint { red, orange, yellow, green, teal, blue, violet, pink };

    constexpr std::size_t tint_count = 8;

    constexpr std::size_t most_stops    = 8;                // of a gradient
    constexpr float       glass_opacity = 0.68f;            // of `deep`, under the text that is over the paint

    /// The pill under the name of an object that is over the scene: dark in every theme.
    const glm::vec3       scene_label_color   = { 0.047f, 0.039f, 0.094f };
    constexpr float       scene_label_opacity = 0.69f;

    /// Colours of the editor, from 0 to 1.
    struct Theme
    {
        std::string name;

        glm::vec3 deep;                                     // behind the windows
        glm::vec3 window;
        glm::vec3 raised;                                   // buttons and fields
        glm::vec3 text;
        glm::vec3 dim;                                      // text that matters less
        glm::vec3 accent;                                   // selected, active

        /// Of the bar at the top and of what is highlighted: from two to eight colours, left to right.
        std::vector< glm::vec3 >            gradient;
        std::array< glm::vec3, tint_count > tints;

        const glm::vec3 & get (Tint tint) const { return tints[std::size_t(tint)]; }

        /// 0 is the left end of the gradient and 1 the right one. Mixed as the eye sees it: it never goes through grey.
        glm::vec3 along_gradient (float place) const;

        bool is_light () const;
    };

    const std::vector< Theme > & get_themes ();

    /// From 1 (the same colour) to 21 (black on white), as in the accessibility guidelines (WCAG).
    /// Text needs 4.5 to be read well.
    float compute_contrast (const glm::vec3 & a, const glm::vec3 & b);

    /// Black or white, the one that is read better on that colour.
    glm::vec3 choose_text_color (const glm::vec3 & background);

    // ---- Colours that melt

    /// Between two colours, as strong as they are (OKLab).
    glm::vec3 mix_colors (const glm::vec3 & a, const glm::vec3 & b, float amount);

    /// `amount` of a colour over a surface. In a dark theme a surface is never dyed: a dim orange is brown
    /// and a dim yellow is olive, so it is only lit, towards the raised colour and then the text.
    glm::vec3 tone_over (const Theme & theme, const glm::vec3 & color, const glm::vec3 & ground, float amount);

    /// The tint after that one, the last one before the first.
    Tint next_tint (Tint tint);

    /// The tint into which a soft strip of this one goes: the next one, but from yellow to red, because a
    /// dim yellow and a dim green make olive.
    Tint fading_into (Tint tint);

    /// The colour at the end of the fill of a slider of that tint. Yellow goes to orange, not to olive.
    glm::vec3 slider_end (const Theme & theme, Tint tint);

    // ---- Paint: what is chosen, on, or to do next is filled with it

    /// How a button is being touched.
    enum class Press { none, hovered, held };

    /// The paint of something filled, from `top` to `bottom`, and what is read over it.
    struct Fill { glm::vec3 top, bottom, front; };

    /// One hue, lit from above.
    Fill filled (const Theme & theme, Tint tint, Press press = Press::none);

    /// The red of what ends or destroys, deep enough for white text.
    Fill destroying (const Theme & theme, Press press = Press::none);

    /// Under the text of what is chosen in a list, and of an open card.
    glm::vec3 chosen_ground (const Theme & theme, Tint tint, bool hovered = false);

    /// A tint for an icon over that pill: made lighter if the theme has it too dark to be seen there.
    glm::vec3 tint_over_scene (const Theme & theme, Tint tint);

    /// The worst contrast of the text over the glass, whatever the paint has behind.
    float contrast_on_glass (const Theme & theme);

    // ---- Themes of the user

    /// Something of a theme that cannot be read well, in words for who is making it.
    struct Theme_Problem
    {
        std::string text;
        float       contrast;                               // what it has
        float       needed;
    };

    /// As the file of a theme: the colours as "#RRGGBB".
    std::string to_text (const Theme & theme);

    /// Throws if it is not a theme. What is missing comes from Reef, or from Pearl if the window is light.
    Theme theme_from_text (const std::string & text);

    /// A whole theme around one colour. Its text can always be read.
    Theme make_theme (const std::string & name, const glm::vec3 & color, bool light);

    std::vector< Theme_Problem > find_problems (const Theme & theme);

    /// The nearest theme with no problems. One that has none is not touched.
    Theme fix_contrast (Theme theme);

}
