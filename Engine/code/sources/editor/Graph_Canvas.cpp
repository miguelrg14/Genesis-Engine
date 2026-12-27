// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The canvas of the animation window: states as boxes and transitions as arrows.

#include "Animation_View.hpp"

#include "Widgets.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engine
{

    namespace
    {

        constexpr glm::vec2 box_half { 5.5f, 1.8f };        // in texts
        constexpr float     apart = 1.1f;                   // two arrows that go both ways

        ImVec2    to_im  (const glm::vec2 & value) { return { value.x, value.y }; }
        glm::vec2 to_glm (const ImVec2    & value) { return { value.x, value.y }; }

        bool contains (const glm::vec2 & middle, const glm::vec2 & half, const glm::vec2 & point)
        {
            return std::abs (point.x - middle.x) <= half.x && std::abs (point.y - middle.y) <= half.y;
        }

        /// A text that does not go out of `width`.
        void add_text (ImDrawList & list, ImFont * font, float size, const glm::vec2 & at, float width, ImU32 color, const std::string & text)
        {
            const ImVec4 clip (at.x, at.y, at.x + width, at.y + size * 1.5f);

            list.AddText (font, size, to_im (at), color, text.c_str (), nullptr, 0.f, &clip);
        }

        std::string describe (const Animation_Graph::State & state)
        {
            if (state.clips.empty ())     return "lets the layer below through";
            if (state.clips.size () == 1) return state.clips[0].clip;

            return state.clips.front ().clip + " to " + state.clips.back ().clip + " by " + (state.parameter.empty () ? "?" : state.parameter);
        }

        Tint tint_of (const Animation_Graph::State & state)
        {
            return state.clips.empty () ? Tint::violet : state.clips.size () == 1 ? Tint::blue : Tint::teal;
        }

    }

    glm::vec2 Animation_View::any_box_place () const
    {
        if (any_moved) return any_place;

        const Graph::Layer * current = current_layer ();

        if (!current || current->states.empty ()) return { 0.f, -5.f };

        glm::vec2 least = current->states.front ().place;

        for (const Graph::State & state : current->states) least = glm::min (least, state.place);

        return least - glm::vec2(0.f, 5.f);
    }

    void Animation_View::fit (const glm::vec2 & size)
    {
        const Graph::Layer * current = current_layer ();

        if (!current) return;

        glm::vec2 least = any_box_place (), most = least;

        for (const Graph::State & state : current->states) { least = glm::min (least, state.place); most = glm::max (most, state.place); }

        const glm::vec2 wanted = most - least + box_half * 2.f + glm::vec2(2.f);
        const glm::vec2 room   = size / ui::em ();

        view.center = (least + most) * 0.5f;
        view.zoom   = std::clamp (std::min (room.x / wanted.x, room.y / wanted.y), Graph_View::smallest, 1.3f);
    }

    void Animation_View::see_chosen ()
    {
        glm::vec2 sum (0.f);
        int       count = 0;

        for (const std::string & name : choice.states) if (const Graph::State * state = find_state (name)) { sum += state->place; ++count; }

        if (count) view.center = sum / float(count);
        else       needs_fit = true;
    }

    void Animation_View::choose_state (const std::string & name, bool adds)
    {
        std::vector< std::string > states = adds ? choice.states : std::vector< std::string >{};

        const auto found = std::ranges::find (states, name);

        if (found == states.end ()) states.push_back (name);
        else if (adds)              states.erase (found);

        choice        = {};
        choice.states = std::move(states);
    }

    void Animation_View::choose_arrow (const std::string & from, const std::string & to)
    {
        choice       = {};
        choice.arrow = true;
        choice.from  = from;
        choice.to    = to;
    }

    void Animation_View::start_rename (const std::string & name)
    {
        renamed       = name;
        rename_starts = true;
        std::snprintf (typed, sizeof(typed), "%s", name.c_str ());
    }

    void Animation_View::add_state (const glm::vec2 & place, const std::string & clip)
    {
        Graph::Layer * current = current_layer ();

        if (!current) return;

        std::vector< std::string > taken;
        for (const Graph::State & each : current->states) taken.push_back (each.name);

        Graph::State state;
        state.name  = free_name (taken, clip.empty () ? "State" : clip);
        state.place = glm::round (place);
        if (!clip.empty ()) state.clips = { { clip } };

        if (current->states.empty ()) current->first = state.name;

        choose_state (state.name, false);
        current->states.push_back (std::move(state));
        changed ();

        if (clip.empty ()) start_rename (choice.states.front ());
    }

    void Animation_View::link (const std::string & from, const std::string & to)
    {
        Graph::Layer * current = current_layer ();

        if (!current || from == to || to.empty ()) return;

        Graph::Transition transition;
        transition.from = from;
        transition.to   = to;

        current->transitions.push_back (std::move(transition));
        choose_arrow (from, to);
        changed ();
    }

    // ------------------------------------------------------------------------

    void Animation_View::draw_canvas (const glm::vec2 & size, const std::vector< Graph_Problem > & problems)
    {
        Graph::Layer * current = current_layer ();

        const float  em     = ui::em ();
        const ImVec2 corner = ImGui::GetCursorScreenPos ();
        const ImVec2 end (corner.x + size.x, corner.y + size.y);
        const float  round  = ImGui::GetStyle ().ChildRounding;

        ImGui::PushID ("canvas");
        ImGui::BeginGroup ();

        // Also when the window changes its size, while the view has not been touched.
        if (size.x > em * 4.f && (needs_fit || (!view_moved && size != fitted_size)))
        {
            fit (size);
            needs_fit   = false;
            view_moved  = false;
            fitted_size = size;
        }

        ImGui::SetNextItemAllowOverlap ();
        ImGui::InvisibleButton ("ground", to_im (size), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);

        const ImGuiIO & io      = ImGui::GetIO ();
        const bool      hovered = ImGui::IsItemHovered ();

        const auto dropped_clip = [&]
        {
            std::string clip;

            if (ImGui::BeginDragDropTarget ())
            {
                if (const ImGuiPayload * payload = ImGui::AcceptDragDropPayload ("ANIMATION_CLIP")) clip = static_cast< const char * >(payload->Data);
                ImGui::EndDragDropTarget ();
            }

            return clip;
        } ();

        if (hovered) ImGui::SetItemKeyOwner (ImGuiKey_MouseWheelY);

        const glm::vec2 middle = to_glm (corner) + size * 0.5f;
        const glm::vec2 mouse  = to_glm (io.MousePos);

        if (hovered && io.MouseWheel != 0.f)
        {
            view.zoom_at (mouse, std::pow (1.12f, io.MouseWheel), middle, em);
            view_moved = true;
        }

        const glm::vec2 point = view.to_graph (mouse, middle, em);
        const float     zoom  = view.zoom;
        const float     unit  = em * zoom;

        const auto on_screen = [&] (const glm::vec2 & place) { return view.to_screen (place, middle, em); };

        ImDrawList & list = *ImGui::GetWindowDrawList ();

        const Theme & theme = ui::theme ();

        list.AddRectFilled (corner, end, ui::color (theme.deep), round);
        list.PushClipRect  (corner, end, true);

        // Soft light of two colours in the corners: the ground is not a flat hole.
        {
            const float     radius = std::max (size.x, size.y) * 0.45f;
            const glm::vec2 lights[] = { to_glm (corner) + glm::vec2(size.x * 0.05f, size.y * 0.1f), to_glm (corner) + size * glm::vec2(0.95f, 0.9f) };
            const Tint      tints [] = { Tint::violet, Tint::pink };

            for (int light = 0; light < 2; ++light)
            {
                for (int ring = 10; ring > 0; --ring) list.AddCircleFilled (to_im (lights[light]), radius * float(ring) / 10.f, ui::color (ui::theme ().get (tints[light]), 0.009f), 48);
            }
        }

        if (zoom >= 0.6f)
        {
            const float     step  = unit * 2.f;
            const glm::vec2 first = on_screen (glm::floor (view.to_graph (to_glm (corner), middle, em) / 2.f) * 2.f);
            const ImU32     dot   = ui::color (theme.dim, 0.4f);

            for (float x = first.x; x < end.x; x += step)
            {
                for (float y = first.y; y < end.y; y += step) list.AddRectFilled ({ x, y }, { x + ui::px (2.f), y + ui::px (2.f) }, dot);
            }
        }

        if (!current) { list.PopClipRect (); ImGui::EndGroup (); ImGui::PopID (); return; }

        // Where the characters are: the watched one while the game runs, or the preview.

        const Animation_Player::Moment * moment = shown_moment ();

        const std::string active  = moment ? moment->name : std::string{};
        const std::string leaving = moment && moment->fade < 1.f ? moment->from_name : std::string{};

        // What is under the mouse.

        const glm::vec2 any = any_box_place ();

        std::string over_state;
        bool        over_any = false;

        for (const Graph::State & state : current->states) if (contains (state.place, box_half, point)) over_state = state.name;

        if (over_state.empty ()) over_any = contains (any, box_half, point);

        // The dot at the right edge of a box, from which an arrow is pulled.
        const auto handle_of = [&] (const glm::vec2 & place) { return place + glm::vec2(box_half.x, 0.f); };

        std::string handle;
        bool        on_handle = false;

        for (const Graph::State & state : current->states)
        {
            if (glm::distance (point, handle_of (state.place)) < 0.8f) { handle = state.name; on_handle = true; }
        }

        if (!on_handle && glm::distance (point, handle_of (any)) < 0.8f) { handle.clear (); on_handle = true; }

        // Arrows: one for each pair of boxes, with all the transitions between them.

        struct Line { std::string from, to; int count; Arrow arrow; bool bad; };

        std::vector< Line > lines;

        for (std::size_t i = 0; i < current->transitions.size (); ++i)
        {
            const Graph::Transition & transition = current->transitions[i];

            const bool bad = std::ranges::any_of (problems, [&] (const Graph_Problem & problem) { return problem.layer == int(layer) && problem.transition == int(i); });

            const auto same = std::ranges::find_if (lines, [&] (const Line & line) { return line.from == transition.from && line.to == transition.to; });

            if (same != lines.end ()) { ++same->count; same->bad |= bad; continue; }

            const Graph::State * from = find_state (transition.from);
            const Graph::State * to   = find_state (transition.to);

            if ((!from && !transition.from.empty ()) || !to) continue;

            const bool opposite = !transition.from.empty () && std::ranges::any_of (current->transitions, [&] (const Graph::Transition & other)
            {
                return other.from == transition.to && other.to == transition.from;
            });

            lines.push_back ({ transition.from, transition.to, 1, make_arrow (from ? from->place : any, to->place, box_half + glm::vec2(0.2f), opposite, apart), bad });
        }

        const Line * over_line = nullptr;

        if (hovered && over_state.empty () && !over_any && !on_handle)
        {
            float best = std::max (0.6f, 8.f / unit);

            for (const Line & line : lines) if (const float away = distance_to_arrow (line.arrow, point); away < best) { best = away; over_line = &line; }
        }

        // ---- Mouse.

        const bool space = ImGui::IsKeyDown (ImGuiKey_Space);

        if (ImGui::IsItemClicked (ImGuiMouseButton_Middle) || (space && ImGui::IsItemClicked (ImGuiMouseButton_Left)))
        {
            drag = Drag::pan;
            ImGui::SetWindowFocus ();
        }
        else if (ImGui::IsItemClicked (ImGuiMouseButton_Left))
        {
            grabbed = point;

            if (on_handle)
            {
                drag   = Drag::link;
                linked = handle;
            }
            else if (!over_state.empty ())
            {
                if (io.KeyCtrl) choose_state (over_state, true);
                else
                {
                    if (!std::ranges::count (choice.states, over_state)) choose_state (over_state, false);

                    // Also one that was chosen already: it is played again.
                    play_in_preview ({ Preview_Choice::Kind::state, current->name, over_state });
                }

                if (ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left)) start_rename (over_state);
                else
                {
                    drag = Drag::states;
                    places.clear ();
                    for (const std::string & name : choice.states) places.push_back (find_state (name)->place);
                }
            }
            else if (over_any)
            {
                drag      = Drag::states;
                any_place = any;
                any_moved = true;
                choice    = {};
                places    = { any };
            }
            else if (over_line)
            {
                choose_arrow (over_line->from, over_line->to);
                tab = 2;
            }
            else if (ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left)) add_state (point);
            else
            {
                drag = Drag::box;
                if (!io.KeyCtrl) choice = {};
                before_box = choice.states;
            }
        }
        else if (ImGui::IsItemClicked (ImGuiMouseButton_Right))
        {
            ImGui::SetWindowFocus ();

            menu_point = point;
            menu_state = over_state;
            any_menu   = over_any;
            arrow_menu = over_line != nullptr;

            if (!over_state.empty () && !std::ranges::count (choice.states, over_state)) choose_state (over_state, false);
            if (over_line) choose_arrow (over_line->from, over_line->to);

            ImGui::OpenPopup ("menu");
        }

        const bool held = ImGui::IsItemActive ();

        if (drag == Drag::pan && held)
        {
            view.center -= to_glm (io.MouseDelta) / unit;
            view_moved = true;
        }

        if (drag == Drag::states && held && ImGui::IsMouseDragging (ImGuiMouseButton_Left))
        {
            const glm::vec2 way = point - grabbed;

            const auto moved = [&] (const glm::vec2 & from) { return io.KeyAlt ? from + way : glm::round (from + way); };

            if (choice.states.empty () && places.size () == 1) any_place = moved (places[0]);
            else for (std::size_t i = 0; i < choice.states.size () && i < places.size (); ++i)
            {
                Graph::State * state = find_state (choice.states[i]);

                // Where a box is changes no character: the version stays.
                if (state && state->place != moved (places[i])) { state->place = moved (places[i]); ui::mark_touched (); }
            }
        }

        if (drag == Drag::box && held)
        {
            const glm::vec2 least = glm::min (grabbed, point), most = glm::max (grabbed, point);

            choice.states = before_box;

            for (const Graph::State & state : current->states)
            {
                const bool inside = glm::all (glm::greaterThan (state.place + box_half, least)) && glm::all (glm::lessThan (state.place - box_half, most));

                if (inside && !std::ranges::count (choice.states, state.name)) choice.states.push_back (state.name);
            }
        }

        if (drag == Drag::link && ImGui::IsKeyPressed (ImGuiKey_Escape, false)) drag = Drag::none;

        const Drag dragging = drag;

        if (drag != Drag::none && !held)
        {
            if (drag == Drag::link && !over_state.empty ()) link (linked, over_state);

            drag = Drag::none;
        }

        // ---- Arrows.

        const float thick = std::max (0.16f * unit, ui::px (1.5f));

        const auto head = [&] (const glm::vec2 & at, const glm::vec2 & way, float length, ImU32 color)
        {
            const float     long_side = glm::length (way);
            const glm::vec2 forward   = long_side > 1e-4f ? way / long_side : glm::vec2(1.f, 0.f);
            const glm::vec2 side (forward.y, -forward.x);

            list.AddTriangleFilled (to_im (at + forward * length * 0.6f), to_im (at - forward * length * 0.4f + side * length * 0.55f),
                                    to_im (at - forward * length * 0.4f - side * length * 0.55f), color);
        };

        for (const Line & line : lines)
        {
            const bool chosen = choice.arrow && choice.from == line.from && choice.to == line.to;
            const bool over   = &line == over_line;

            const glm::vec2 from = on_screen (line.arrow.from), to = on_screen (line.arrow.to);

            const ImU32 color = chosen   ? ui::color (theme.accent)
                              : line.bad ? ui::color (Tint::orange)
                              : over     ? ui::color (theme.text)
                              : line.from.empty () ? ui::color (Tint::orange, 0.55f) : ui::color (theme.dim, 0.9f);

            list.AddLine (to_im (from), to_im (to), color, chosen ? thick * 1.7f : thick);

            // The change that is happening fills its arrow.
            if (moment && !leaving.empty () && line.to == active && (line.from == leaving || line.from.empty ()))
            {
                list.AddLine (to_im (from), to_im (glm::mix (from, to, moment->fade)), ui::color (Tint::yellow), thick * 2.f);
            }

            head (on_screen (line.arrow.head), to - from, 0.9f * unit, color);

            if (line.count > 1 && zoom >= 0.5f)
            {
                char count [8];
                std::snprintf (count, sizeof(count), "x%d", line.count);
                list.AddText (ImGui::GetFont (), unit * 0.85f, to_im (on_screen (line.arrow.head) + glm::vec2(unit * 0.5f, -unit)), color, count);
            }
        }

        if (dragging == Drag::link)
        {
            const Graph::State * from  = find_state (linked);
            const glm::vec2      start = on_screen (handle_of (from ? from->place : any));

            list.AddLine (to_im (start), to_im (mouse), ui::color (theme.accent), thick * 1.5f);
            head (mouse, mouse - start, 0.9f * unit, ui::color (theme.accent));
        }

        // ---- Boxes.

        const auto draw_box = [&] (const glm::vec2 & place, Tint tint, const std::string & title, const std::string & under, bool chosen, bool over,
                                   bool first, const std::string & problem, bool is_active, bool is_left)
        {
            const glm::vec2 from  = on_screen (place - box_half), to = on_screen (place + box_half);
            const float     bend  = 0.6f * unit;
            const float     alpha = is_left ? 0.6f : 1.f;

            // A shadow, so that the boxes lie over the arrows.
            list.AddRectFilled (to_im (from + glm::vec2(0.f, 0.3f * unit)), to_im (to + glm::vec2(0.f, 0.3f * unit)), IM_COL32(0, 0, 0, 50), bend);
            list.AddRectFilled (to_im (from), to_im (to), ui::color (theme.window), bend);
            ui::draw_fade      (list, to_im (from), to_im (to), ui::tone (theme.get (tint), theme.window, 0.34f * alpha),
                                ui::tone (theme.get (fading_into (tint)), theme.window, 0.14f * alpha), bend, ImDrawFlags_RoundCornersAll);

            list.AddRectFilled (to_im (from), { from.x + 0.45f * unit, to.y }, ui::color (theme.get (tint), alpha), bend, ImDrawFlags_RoundCornersLeft);

            const float text_x = from.x + 1.1f * unit;
            const float width  = to.x - text_x - 0.7f * unit;

            if (zoom >= 0.5f)
            {
                add_text (list, ui::bold (),     unit,         { text_x, from.y + 0.55f * unit }, width, ui::color (theme.text, alpha), title);
                add_text (list, ImGui::GetFont (), unit * 0.85f, { text_x, from.y + 1.95f * unit }, width, ui::color (theme.dim,  alpha), under);
            }
            else add_text (list, ui::bold (), em * 0.75f, { from.x + 0.8f * unit, (from.y + to.y) * 0.5f - em * 0.38f }, to.x - from.x - 0.9f * unit, ui::color (theme.text), title);

            if (first)
            {
                list.AddCircleFilled (to_im ({ to.x - 0.8f * unit, from.y + 0.8f * unit }), 0.36f * unit, ui::color (Tint::green));
            }

            if (is_active)
            {
                if (ui::has_less_motion ()) list.AddRect (to_im (from), to_im (to), ui::color (Tint::yellow), bend, std::max (0.2f * unit, 2.f));
                else ui::draw_glow_frame (list, to_im (from), to_im (to), bend, true, unit, false);
            }

            if (!problem.empty ()) list.AddRect (to_im (from), to_im (to), ui::color (Tint::orange), bend, std::max (0.14f * unit, 1.5f));

            if (chosen)
            {
                const glm::vec2 out (ui::px (3.f));

                list.AddRect (to_im (from),       to_im (to),       ui::color (theme.accent),       bend,               ui::px (2.f));
                list.AddRect (to_im (from - out), to_im (to + out), ui::color (theme.accent, 0.4f), bend + ui::px (3.f), ui::px (2.f));
            }
            else if (over) list.AddRect (to_im (from), to_im (to), ui::color (theme.text, 0.45f), bend, ui::px (1.f));

            // Where it is in its clip.
            if (is_active && moment)
            {
                const glm::vec2 low (from.x + 1.1f * unit, to.y - 0.42f * unit);
                const float     whole = to.x - from.x - 1.8f * unit;

                list.AddRectFilled (to_im (low), { low.x + whole, low.y + 0.22f * unit }, ui::color (theme.deep, 0.7f), 0.11f * unit);
                list.AddRectFilled (to_im (low), { low.x + whole * std::clamp (moment->phase, 0.f, 1.f), low.y + 0.22f * unit }, ui::color (Tint::yellow), 0.11f * unit);
            }
        };

        {
            draw_box (any, Tint::orange, "Any state", "arrows from everywhere", false, over_any && hovered, false, {}, false, false);
        }

        for (std::size_t i = 0; i < current->states.size (); ++i)
        {
            const Graph::State & state = current->states[i];

            std::string problem;

            for (const Graph_Problem & each : problems) if (each.layer == int(layer) && each.state == int(i) && each.transition < 0) problem = each.text;

            const bool chosen = std::ranges::count (choice.states, state.name) != 0;
            const bool over   = hovered && over_state == state.name;

            draw_box (state.place, tint_of (state), state.name == renamed ? std::string{} : state.name, describe (state), chosen, over,
                      current->first == state.name, problem, active == state.name, leaving == state.name);

            if (over && !problem.empty () && dragging == Drag::none) ImGui::SetTooltip ("%s", problem.c_str ());
        }

        // The dot to pull an arrow from.
        if (hovered && dragging == Drag::none && (on_handle || over_any || !over_state.empty ()))
        {
            const std::string    of    = on_handle ? handle : over_state;
            const Graph::State * state = find_state (of);
            const glm::vec2      at    = on_screen (handle_of (state ? state->place : any));

            list.AddCircleFilled (to_im (at), (on_handle ? 0.55f : 0.4f) * unit, ui::color (theme.accent));
            list.AddCircle       (to_im (at), (on_handle ? 0.55f : 0.4f) * unit, ui::color (theme.text), 0, ui::px (1.5f));

            if (on_handle) ImGui::SetTooltip ("Drag to a state to make an arrow");
        }

        if (dragging == Drag::box)
        {
            const glm::vec2 from = on_screen (glm::min (grabbed, point)), to = on_screen (glm::max (grabbed, point));

            list.AddRectFilled (to_im (from), to_im (to), ui::color (theme.accent, 0.12f));
            list.AddRect       (to_im (from), to_im (to), ui::color (theme.accent, 0.8f));
        }

        if (size.x > em * 16.f && size.y > em * 12.f)
        {
            const char * const help = size.x > em * 34.f ? "Double click: new state.  Drag the dot of a box: arrow.  Middle drag: move.  Wheel: zoom."
                                                         : "Double click: new state";

            add_text (list, ImGui::GetFont (), em * 0.8f, { corner.x + em * 0.7f, end.y - em * 1.4f }, size.x - em * 1.4f, ui::color (theme.dim, 0.8f), help);
        }

        list.PopClipRect ();
        list.AddRect     (corner, end, ui::color (theme.accent, focused ? 0.45f : 0.2f), round);

        // ---- The name that is being typed.

        if (const Graph::State * state = renamed.empty () ? nullptr : find_state (renamed))
        {
            const glm::vec2 at = on_screen (state->place - box_half) + glm::vec2(unit, unit * 0.45f);

            ImGui::SetCursorScreenPos (to_im (at));
            ImGui::SetNextItemWidth   (std::max ((box_half.x * 2.f - 2.f) * unit, em * 6.f));

            if (rename_starts) ImGui::SetKeyboardFocusHere ();

            const bool entered = ImGui::InputText ("##state", typed, sizeof(typed), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            const bool left    = !rename_starts && ImGui::IsItemDeactivated ();

            rename_starts = false;

            if (entered || left)
            {
                const std::string name = typed, old = renamed;

                renamed.clear ();

                if (!ImGui::IsKeyPressed (ImGuiKey_Escape, false) && !name.empty () && name != old && !find_state (name))
                {
                    rename_state (*graph, layer, old, name);
                    for (std::string & each : choice.states) if (each == old) each = name;
                    if (watch.kind == Preview_Choice::Kind::state && watch.name == old) watch.name = solo_of.name = name;
                    changed ();
                }
            }
        }

        if (!dropped_clip.empty ()) add_state (point, dropped_clip);

        draw_menu ();

        ImGui::SetCursorScreenPos (corner);
        ImGui::Dummy     (to_im (size));
        ImGui::EndGroup  ();
        ImGui::PopID     ();
    }

    void Animation_View::draw_menu ()
    {
        if (!ImGui::BeginPopup ("menu")) return;

        Graph::Layer * current = current_layer ();

        if (!current) { ImGui::EndPopup (); return; }

        const auto go_to = [&] (const std::string & from)
        {
            if (!ui::begin_menu (Icon::right, Tint::teal, "Go to...")) return;

            for (const Graph::State & state : current->states) if (state.name != from && ui::menu_item (Icon::animation, tint_of (state), state.name.c_str ())) link (from, state.name);

            ImGui::EndMenu ();
        };

        if (arrow_menu)
        {
            if (ui::menu_item (Icon::trash, Tint::red, "Delete the arrow", "Del")) remove_chosen ();
        }
        else if (any_menu) go_to ({});
        else if (find_state (menu_state))
        {
            go_to (menu_state);

            if (ui::menu_item (Icon::play,   Tint::green,  "Start here", nullptr, current->first == menu_state)) { current->first = menu_state; changed (); }
            if (ui::menu_item (Icon::pencil, Tint::violet, "Rename"))                    start_rename     (menu_state);
            if (ui::menu_item (Icon::copy,   Tint::blue,   "Duplicate", "Ctrl+D"))       duplicate_chosen ();
            if (ui::menu_item (Icon::trash,  Tint::red,    "Delete", "Del"))             remove_chosen    ();
        }
        else
        {
            if (ui::menu_item (Icon::plus,   Tint::green,  "New state"))              add_state     (menu_point);
            if (ui::menu_item (Icon::list,   Tint::violet, "Arrange the states"))     arrange_layer ();
            if (ui::menu_item (Icon::expand, Tint::teal,   "See the whole graph"))    needs_fit = true;
        }

        ImGui::EndPopup ();
    }

}
