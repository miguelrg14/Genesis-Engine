// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Launcher_App.hpp"

#include <core/Platform.hpp>

#include <glad/glad.h>
#include <stb_image.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace launcher_app
{

    Pixels decode_picture (const std::vector< std::uint8_t > & bytes)
    {
        Pixels pixels;
        int    channels = 0;

        // The size first: a picture of a project is of 640 x 360, and a huge one is not read.
        if (!stbi_info_from_memory (bytes.data (), int(bytes.size ()), &pixels.width, &pixels.height, &channels) || pixels.width > 4096 || pixels.height > 4096) return {};

        stbi_uc * const data = stbi_load_from_memory (bytes.data (), int(bytes.size ()), &pixels.width, &pixels.height, &channels, 4);

        if (!data) return {};

        pixels.rgba.assign (data, data + std::size_t(pixels.width) * std::size_t(pixels.height) * 4);
        stbi_image_free (data);

        return pixels;
    }

    Picture make_texture (const Pixels & pixels)
    {
        if (pixels.rgba.empty ()) return {};

        Picture picture { 0, pixels.width, pixels.height };

        glGenTextures   (1, &picture.texture);
        glBindTexture   (GL_TEXTURE_2D, picture.texture);
        glPixelStorei   (GL_UNPACK_ROW_LENGTH, 0);
        glTexImage2D    (GL_TEXTURE_2D, 0, GL_RGBA8, pixels.width, pixels.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.rgba.data ());
        glGenerateMipmap (GL_TEXTURE_2D);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return picture;
    }

    Picture load_resource_picture (const wchar_t * name)
    {
        const HRSRC found = FindResourceW (nullptr, name, reinterpret_cast< LPCWSTR >(RT_RCDATA));

        if (!found) return {};

        const auto * const data = static_cast< const std::uint8_t * >(LockResource (LoadResource (nullptr, found)));

        return make_texture (decode_picture ({ data, data + SizeofResource (nullptr, found) }));
    }

    namespace
    {

        ImFont * font_of (bool bold) { return bold ? ui::bold () : ImGui::GetIO ().Fonts->Fonts[0]; }

        /// ImGui measures a font from its top to its bottom, not by its em.
        float font_size (float size) { return px (size * 1.16f); }

    }

    ImVec2 measure (float size, const std::string & what, bool bold, float wrap)
    {
        return font_of (bold)->CalcTextSizeA (font_size (size), FLT_MAX, wrap, what.c_str ());
    }

    ImVec2 text (ImDrawList & list, const ImVec2 & at, float size, ImU32 color, const std::string & what, bool bold, float width, bool wraps)
    {
        ImFont * const font = font_of (bold);
        const ImVec2   place (std::floor (at.x), std::floor (at.y));

        if (width > 0.f && !wraps && measure (size, what, bold).x > width)
        {
            std::string cut = what;

            // Whole letters of UTF-8.
            while (!cut.empty () && measure (size, cut + "...", bold).x > width)
            {
                while (!cut.empty () && (std::uint8_t(cut.back ()) & 0xC0) == 0x80) cut.pop_back ();
                if (!cut.empty ()) cut.pop_back ();
            }

            return text (list, at, size, color, cut + "...", bold);
        }

        list.AddText (font, font_size (size), place, color, what.c_str (), nullptr, wraps ? width : 0.f);

        return measure (size, what, bold, wraps ? width : 0.f);
    }

    void draw_picture (ImDrawList & list, const Picture & picture, const ImVec2 & from, const ImVec2 & to, float round, ImDrawFlags corners, ImU32 tint)
    {
        if (!picture.texture) return;

        const float wide = (to.x - from.x) / std::max (to.y - from.y, 1.f), own = float(picture.width) / float(picture.height);

        ImVec2 first (0.f, 0.f), last (1.f, 1.f);

        if (own > wide) { first.x = (1.f - wide / own) * 0.5f; last.x = 1.f - first.x; }
        else            { first.y = (1.f - own / wide) * 0.5f; last.y = 1.f - first.y; }

        list.AddImageRounded (ImTextureRef(ImTextureID(picture.texture)), from, to, first, last, tint, round, corners);
    }

    void draw_empty_scene (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float round, ImDrawFlags corners)
    {
        const float width = to.x - from.x, height = to.y - from.y, horizon = std::floor (from.y + height * 0.54f);

        ui::draw_fade (list, from, { to.x, horizon }, { 0.24f, 0.50f, 0.77f }, { 0.86f, 0.92f, 0.96f }, round, corners & ImDrawFlags_RoundCornersTop ? ImDrawFlags_RoundCornersTop : ImDrawFlags_RoundCornersNone, { 0.f, 1.f });
        ui::draw_fade (list, { from.x, horizon }, to, { 0.72f, 0.78f, 0.82f }, { 0.49f, 0.54f, 0.59f }, round, corners & ImDrawFlags_RoundCornersBottom ? ImDrawFlags_RoundCornersBottom : ImDrawFlags_RoundCornersNone, { 0.f, 1.f });

        list.PushClipRect (from, to, true);

        const float middle = from.x + width * 0.5f;
        const ImU32 line   = IM_COL32(255, 255, 255, 96);

        for (int i = -9; i <= 9; ++i) list.AddLine ({ middle + float(i) * width * 0.0225f, horizon }, { middle + float(i) * width * 0.18f, to.y }, line);

        for (const float part : { 0.03f, 0.10f, 0.21f, 0.38f, 0.62f, 0.93f }) list.AddLine ({ from.x, horizon + (to.y - horizon) * part }, { to.x, horizon + (to.y - horizon) * part }, line);

        const ImVec2 sun (from.x + width * 0.73f, from.y + height * 0.2f);

        list.AddCircleFilled (sun, height * 0.12f, IM_COL32(255, 246, 218, 64));
        list.AddCircleFilled (sun, height * 0.07f, IM_COL32(255, 246, 218, 255));
        list.PopClipRect ();
    }

    float chip (ImDrawList & list, const ImVec2 & at, const std::string & what, ImU32 ground, std::optional< Icon > icon, Tint tint)
    {
        const float height = px (23.f), side = px (14.f), inside = px (9.f);
        const float width  = measure (13.f, what).x + inside * 2.f + (icon ? side + px (6.f) : 0.f);

        list.AddRectFilled (at, { at.x + width, at.y + height }, ground, height * 0.5f);

        float x = at.x + inside;

        if (icon) { ui::draw_icon (list, *icon, { x, at.y + (height - side) * 0.5f }, side, ui::color (tint)); x += side + px (6.f); }

        text (list, { x, at.y + (height - measure (13.f, what).y) * 0.5f }, 13.f, ui::color (ui::theme ().text), what);

        return width;
    }

    void paint_frame (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float zoom, float round, const glm::vec3 & inside)
    {
        const float border = px (3.f);

        ui::draw_paint (list, from, to, ui::theme (), zoom, round);

        list.AddRectFilled ({ from.x + border, from.y + border }, { to.x - border, to.y - border }, ui::color (inside), round - border);
    }

    void paint_bar (ImDrawList & list, const ImVec2 & from, const ImVec2 & to, float part)
    {
        const float round = (to.y - from.y) * 0.5f;

        list.AddRectFilled (from, to, ui::color (engine::mix_colors (ui::theme ().raised, ui::theme ().text, 0.1f)), round);

        const float end = from.x + std::max (to.y - from.y, (to.x - from.x) * std::clamp (part, 0.f, 1.f));

        ui::draw_paint (list, from, { end, to.y }, ui::theme (), 0.5f, round);
    }

    float button_width (const char * label)
    {
        // As big_button: the icon, the text and their air. In bold, the widest of the two.
        return ui::bold ()->CalcTextSizeA (ImGui::GetFontSize (), FLT_MAX, 0.f, label).x + ImGui::GetFontSize () * 3.f;
    }

    bool button_at (const ImVec2 & at, const char * label, Icon icon, Tint tint, ImVec2 size, ui::Button_Kind kind)
    {
        ImGui::SetCursorScreenPos (at);

        return ui::big_button (label, icon, tint, size, kind);
    }

    bool switch_at (const char * id, const ImVec2 & at, bool & value)
    {
        const float height = px (20.f), width = px (36.f);

        ImGui::SetCursorScreenPos (at);

        const bool pressed = ImGui::InvisibleButton (id, { width, height });

        if (pressed) value = !value;

        const float    place = ui::animate (ImGui::GetItemID (), value ? 1.f : 0.f);
        ImDrawList &   list  = *ImGui::GetWindowDrawList ();
        const auto &   theme = ui::theme ();

        list.AddRectFilled   (at, { at.x + width, at.y + height }, ui::color (engine::mix_colors (engine::mix_colors (theme.raised, theme.text, 0.14f), theme.accent, place)), height * 0.5f);
        list.AddCircleFilled ({ at.x + height * 0.5f + place * (width - height), at.y + height * 0.5f }, height * 0.36f, IM_COL32_WHITE);

        if (ImGui::IsItemHovered () || ImGui::IsItemFocused ()) list.AddRect (at, { at.x + width, at.y + height }, ui::color (theme.accent), height * 0.5f, px (1.5f));

        return pressed;
    }

    glm::vec3 card_ground () { return engine::mix_colors (ui::theme ().window, ui::theme ().raised, 0.42f); }

    std::int64_t now_seconds ()
    {
        return std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now ().time_since_epoch ()).count ();
    }

    std::int64_t seconds_of (const std::string & iso)
    {
        std::tm parts {};

        if (sscanf_s (iso.c_str (), "%d-%d-%dT%d:%d:%d", &parts.tm_year, &parts.tm_mon, &parts.tm_mday, &parts.tm_hour, &parts.tm_min, &parts.tm_sec) < 3) return 0;

        parts.tm_year -= 1900;
        parts.tm_mon  -= 1;

        return std::max< std::int64_t > (_mkgmtime (&parts), 0);
    }

    namespace
    {

        std::tm local_of (std::int64_t then)
        {
            const std::time_t time = then;
            std::tm           parts {};

            localtime_s (&parts, &time);
            return parts;
        }

    }

    std::string say_age (std::int64_t then)
    {
        if (then <= 0) return "Never opened";

        const std::int64_t seconds = std::max< std::int64_t > (now_seconds () - then, 0);
        const std::int64_t minutes = seconds / 60, hours = minutes / 60, days = hours / 24;

        if (minutes < 2) return "Just now";
        if (hours   < 1) return std::to_string (minutes) + " minutes ago";
        if (hours   < 2) return "1 hour ago";
        if (days    < 1) return std::to_string (hours) + " hours ago";
        if (days    < 2) return "Yesterday";
        if (days    < 7) return std::to_string (days) + " days ago";
        if (days    < 14) return "Last week";
        if (days    < 31) return std::to_string (days / 7) + " weeks ago";
        if (days    < 62) return "Last month";

        return std::to_string (days / 30) + " months ago";
    }

    std::string say_date (std::int64_t then, bool year)
    {
        static constexpr const char * months[] { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };

        const std::tm parts = local_of (then);

        return std::to_string (parts.tm_mday) + ' ' + months[parts.tm_mon] + (year ? ' ' + std::to_string (parts.tm_year + 1900) : std::string{});
    }

    std::string say_time (std::int64_t then)
    {
        const std::tm parts = local_of (then);
        char          written[8];

        std::snprintf (written, sizeof(written), "%02d:%02d", parts.tm_hour, parts.tm_min);
        return written;
    }

    std::string say_size (std::uint64_t bytes)
    {
        char written[24];

        std::snprintf (written, sizeof(written), "%.1f MB", double(bytes) / 1000000.0);
        return written;
    }

}
