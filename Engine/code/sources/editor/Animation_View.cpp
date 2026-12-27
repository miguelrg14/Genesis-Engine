// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Animation_View.hpp"

#include "Asset_Drag.hpp"
#include "Look.hpp"
#include "Widgets.hpp"
#include "core/Log.hpp"
#include "ecs/Registry.hpp"
#include "editor/Actions.hpp"
#include "editor/Asset_Files.hpp"
#include "editor/Editor.hpp"
#include "resources/Resource_Manager.hpp"
#include "systems/Debug_UI_System.hpp"

#include <algorithm>
#include <cstdio>
#include <exception>

namespace engine
{

    namespace
    {

        constexpr const char * kind_names[] = { "number", "toggle", "trigger" };

        constexpr Icon kind_icons[] = { Icon::velocity, Icon::eye,   Icon::play   };
        constexpr Tint kind_tints[] = { Tint::blue,     Tint::green, Tint::orange };

    }

    void Animation_View::show (const std::string & path)
    {
        hold (path);
        workspace.set_open (Workspace::Panel::animation, true);
        workspace.focus    (Workspace::Panel::animation);
    }

    bool Animation_View::is_focused () const { return focused && ImGui::GetFrameCount () - drawn_frame <= 1; }

    void Animation_View::hold (const std::string & path)
    {
        const auto found = services.resources.animation (path);

        if (found == graph) return;

        graph  = found;
        shown  = path;
        choice = {};
        layer  = 0;
        player = {};
        binding.reset ();
        solo_binding.reset ();
        watch = {};
        solo_of = {};
        playing = true;
        renamed.clear ();
        timeline_clip.clear ();
        needs_fit = true;
        any_moved = false;
        drag      = Drag::none;
    }

    void Animation_View::choose_graph ()
    {
        if (const double now = ImGui::GetTime (); now >= files_until)
        {
            files_until = now + 1.0;
            files.clear ();

            for (const Asset_Entry & entry : list_entries (services.resources.get_root ()))
            {
                if (!entry.is_folder && entry.type == Asset_Type::animation) files.push_back (entry.path);
            }
        }

        // Another character is selected: its graph is the one that is wanted.
        const Entity selected = services.debug_ui.get_selected ();

        if (selected != followed)
        {
            followed = selected;

            if (services.registry.valid (selected))
            {
                if (const Animator * animator = services.registry.try_get< Animator >(selected); animator && animator->graph)
                {
                    if (const std::string path = services.resources.name_of (*animator->graph); !path.empty ())
                    {
                        hold (path);
                        watched = selected;
                    }
                }
            }
        }

        if (graph)
        {
            // It can have been renamed.
            if (const std::string now = services.resources.name_of (*graph); !now.empty ()) shown = now;
            else graph.reset ();
        }

        if (graph && !graph->problem.empty () && !std::ranges::count (files, shown)) graph.reset ();

        if (!graph && !files.empty ()) hold (std::ranges::count (files, "animations/fox.json") ? "animations/fox.json" : files.front ());
    }

    void Animation_View::forget_missing ()
    {
        if (!graph) return;

        layer = std::min (layer, graph->layers.empty () ? 0 : graph->layers.size () - 1);

        std::erase_if (choice.states, [this] (const std::string & name) { return !find_state (name); });

        if (choice.arrow)
        {
            const Graph::Layer * current = current_layer ();

            choice.arrow = current && std::ranges::any_of (current->transitions, [this] (const Graph::Transition & each) { return each.from == choice.from && each.to == choice.to; });
        }

        if (choice.event_at >= 0.f && std::ranges::none_of (graph->events, [this] (const Graph::Event & event) { return event.clip == choice.event_clip && event.at == choice.event_at; }))
        {
            choice.event_at = -1.f;
        }

        if (!renamed.empty () && !find_state (renamed)) renamed.clear ();
    }

    void Animation_View::changed ()
    {
        ++graph->version;
        ui::mark_touched ();
    }

    Animator * Animation_View::watched_animator () const
    {
        if (!services.registry.valid (watched)) return nullptr;

        Animator * animator = services.registry.try_get< Animator >(watched);

        return animator && animator->graph == graph ? animator : nullptr;
    }

    bool Animation_View::is_running () const
    {
        return services.editor.get_mode () != Editor::Mode::editing && watched_animator ();
    }

    std::shared_ptr< const Model > Animation_View::find_model () const
    {
        if (!graph || graph->model.empty ()) return nullptr;

        try                                      { return services.resources.model (graph->model); }
        catch (const std::exception & )          { return nullptr; }            // the problems say it
    }

    Animation_Graph::Layer * Animation_View::current_layer () const
    {
        return graph && layer < graph->layers.size () ? &graph->layers[layer] : nullptr;
    }

    Animation_Graph::State * Animation_View::find_state (const std::string & name) const
    {
        if (Graph::Layer * current = current_layer ())
        {
            for (Graph::State & state : current->states) if (state.name == name) return &state;
        }

        return nullptr;
    }

    float Animation_View::value_of (const std::string & parameter) const
    {
        const Animator * animator = is_running () ? watched_animator () : nullptr;

        return (animator ? animator->player : player).get (*graph, parameter);
    }

    void Animation_View::set_value (const std::string & parameter, float value)
    {
        Animator * animator = is_running () ? watched_animator () : nullptr;

        (animator ? animator->player : player).set (*graph, parameter, value);

        for (const Graph::Parameter & each : graph->parameters) if (each.name == parameter) watch = after_a_value (watch, each.kind);
    }

    void Animation_View::play_in_preview (const Preview_Choice & chosen)
    {
        watch   = chosen;
        playing = true;
        choice.event_at = -1.f;                             // of the clip that was seen
        solo = {};
        solo_binding.reset ();
    }

    bool Animation_View::shows_game () const { return watch.kind == Preview_Choice::Kind::graph && is_running (); }

    Animation_Player & Animation_View::shown_player ()
    {
        if (watch.kind != Preview_Choice::Kind::graph) return solo;

        return shows_game () ? watched_animator ()->player : player;
    }

    const Animation_Player::Moment * Animation_View::shown_moment () const
    {
        const Graph::Layer * current = current_layer ();

        if (!current) return nullptr;

        const Animator * animator = is_running () ? watched_animator () : nullptr;

        const bool        alone = !animator && watch.kind != Preview_Choice::Kind::graph;
        const auto      & moments = (animator ? animator->player : alone ? solo : player).get_moments ();
        const std::size_t index = alone ? 0 : layer;

        if (alone && (watch.kind != Preview_Choice::Kind::state || watch.layer != current->name)) return nullptr;

        return index < moments.size () ? &moments[index] : nullptr;
    }

    // ------------------------------------------------------------------------
    // The window

    void Animation_View::draw (bool & open)
    {
        const float em = ui::em ();

        ImGui::SetNextWindowSize ({ em * 72.f, em * 38.f }, ImGuiCond_FirstUseEver);

        if (!ui::begin_panel ("Animation", Icon::animation, Tint::pink, &open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            ui::end_panel ();
            return;
        }

        drawn_frame = ImGui::GetFrameCount ();
        focused     = ImGui::IsWindowFocused (ImGuiFocusedFlags_RootAndChildWindows);

        choose_graph   ();
        forget_missing ();

        if (!graph)
        {
            ImGui::Dummy    ({ 0.f, std::max (ImGui::GetContentRegionAvail ().y * 0.2f - em, 0.f) });
            ui::empty_state (Icon::animation, "No animations yet", "A graph says which clips a character plays and when it changes.");

            const float width = em * 14.f;

            ImGui::SetCursorPosX (std::max ((ImGui::GetWindowWidth () - width) * 0.5f, 0.f));
            if (ui::big_button ("New animation", Icon::plus, Tint::pink, { width, em * 2.2f })) services.actions.run_later ("assets.new_animation");

            ui::end_panel ();
            return;
        }

        if (const auto asset = accept_asset_anywhere (Asset_Type::animation)) hold (asset->path);

        update_preview (ImGui::GetIO ().DeltaTime);

        const std::shared_ptr< const Model > model    = find_model ();
        const std::vector< Graph_Problem >   problems = find_problems (*graph, model.get ());

        draw_bar (problems);

        if (!graph->problem.empty ())
        {
            ui::empty_state (Icon::warning, "This animation cannot be read", "The file stays as it is until it is right.");
            ImGui::PushStyleColor (ImGuiCol_Text, ui::color (Tint::orange));
            ImGui::TextWrapped    ("%s", graph->problem.c_str ());
            ImGui::PopStyleColor  ();
            ui::end_panel ();
            return;
        }

        if (services.editor.get_mode () != Editor::Mode::editing)
        {
            ImGui::PushStyleColor (ImGuiCol_Text, ui::color (Tint::orange));
            ImGui::TextWrapped    ("The game is running: changes to the graph are lost when it stops.");
            ImGui::PopStyleColor  ();
        }

        draw_play_strip ();

        const ImVec2 room   = ImGui::GetContentRegionAvail ();
        const float  gap    = ImGui::GetStyle ().ItemSpacing.x;
        const bool   narrow = room.x < em * 40.f;
        const bool   wide   = room.x >= em * 60.f;
        const bool   low    = room.y < em * 19.f;

        if (narrow)
        {
            static const ui::Segment tabs[] = { { "Graph", Icon::animation, Tint::pink }, { "Values", Icon::list, Tint::blue }, { "Details", Icon::pencil, Tint::violet } };

            ui::segmented ("tabs", tab, tabs, 3);

            const ImVec2 rest = ImGui::GetContentRegionAvail ();

            if (tab == 0) draw_canvas ({ rest.x, rest.y }, problems);
            else
            {
                ImGui::BeginChild ("tab");

                if (tab == 1) draw_values ();
                else
                {
                    draw_preview (std::min (em * 14.f, rest.y * 0.55f));
                    draw_details ();
                }

                ImGui::EndChild ();
            }

            ui::end_panel ();
            return;
        }

        // The events, under all the rest. A low window has room for them only when they are asked for.
        const bool  with_timeline = !low || timeline_open;
        const float timeline      = with_timeline ? em * 6.8f : 0.f;
        const float height        = std::max (room.y - timeline - (with_timeline ? ImGui::GetStyle ().ItemSpacing.y : 0.f), em * 3.f);

        const float left  = em * (wide ? 16.f : 17.f);
        const float right = em * (wide ? 21.f : 17.f);

        ImGui::BeginChild ("left", { left, height });
        if (!wide) draw_preview (std::min (em * 12.f, height * 0.5f));
        draw_values ();
        ImGui::EndChild ();

        ImGui::SameLine ();
        draw_canvas ({ std::max (room.x - left - right - gap * 2.f, em * 8.f), height }, problems);
        ImGui::SameLine ();

        ImGui::BeginChild ("right", { 0.f, height });
        // With its buttons it has to fit, also in a low window.
        if (wide) draw_preview (std::min (std::clamp (height * 0.45f, em * 9.f, em * 17.f), height - ImGui::GetFrameHeightWithSpacing ()));
        draw_details ();
        ImGui::EndChild ();

        if (with_timeline) draw_timeline ({ room.x, timeline });

        ui::end_panel ();
    }

    void Animation_View::draw_new_menu ()
    {
        if (ui::icon_button ("new", Icon::plus, Tint::green, "New animation")) services.actions.run_later ("assets.new_animation");
    }

    void Animation_View::draw_bar (const std::vector< Graph_Problem > & problems)
    {
        const float em     = ui::em ();
        const float side   = ImGui::GetFrameHeight ();
        const float width  = ImGui::GetContentRegionAvail ().x;
        const bool  narrow = width < em * 46.f;

        // Paint behind the bar, so that the window is told apart at a glance.
        const ImVec2 corner = ImGui::GetCursorScreenPos ();
        const float  pad    = em * 0.35f;
        ImDrawList & list   = *ImGui::GetWindowDrawList ();
        const float  round  = ImGui::GetStyle ().ChildRounding;

        ui::draw_paint (list, corner, { corner.x + width, corner.y + side + pad * 2.f }, ui::theme (), 1.6f, round, ImDrawFlags_RoundCornersAll, false);

        const auto glass = [&] (float item_width)
        {
            const ImVec2 at = ImGui::GetCursorScreenPos ();
            ui::draw_glass (list, { at.x - pad * 0.5f, at.y - pad * 0.5f }, { at.x + item_width + pad * 0.5f, at.y + side + pad * 0.5f }, round);
        };

        ImGui::SetCursorScreenPos ({ corner.x + pad, corner.y + pad });

        // The graph.

        const float graph_width = std::min (em * 14.f, width * (narrow ? 0.34f : 0.3f));

        glass (graph_width + side + ImGui::GetStyle ().ItemSpacing.x);

        ImGui::SetNextItemWidth (graph_width);

        const auto name_of_file = [] (const std::string & path) { return Asset{ path, Asset_Type::animation }.get_name (); };

        if (ImGui::BeginCombo ("##graph", name_of_file (shown).c_str ()))
        {
            for (const std::string & file : files)
            {
                if (ImGui::Selectable ((name_of_file (file) + "##" + file).c_str (), file == shown)) hold (file);
            }

            ImGui::EndCombo ();
        }

        ImGui::SetItemTooltip ("%s", shown.c_str ());
        ImGui::SameLine ();
        draw_new_menu ();

        // Whose state is shown.

        std::vector< Entity > users;

        services.registry.view< Animator >().each ([&] (Entity entity, const Animator & animator) { if (animator.graph == graph) users.push_back (entity); });

        if (!std::ranges::count (users, watched)) watched = users.empty () ? null_entity : users.front ();

        const float watch_width = std::min (em * 13.f, width * 0.24f);

        ImGui::SameLine (0.f, em);
        glass (watch_width);
        ImGui::SetNextItemWidth (watch_width);

        const std::string watching = users.empty () ? std::string("Nothing uses it") : (narrow ? std::string{} : std::string("On ")) + name_of (services.registry, watched);

        if (ImGui::BeginCombo ("##watched", watching.c_str ()))
        {
            for (const Entity user : users)
            {
                if (ImGui::Selectable ((name_of (services.registry, user) + "##" + std::to_string (int(user))).c_str (), user == watched))
                {
                    watched  = user;
                    followed = user;
                    services.debug_ui.set_selected (user);
                }
            }

            ImGui::EndCombo ();
        }

        ImGui::SetItemTooltip ("The character whose state and values are shown while the game runs");

        // Buttons.

        const bool  low     = ImGui::GetContentRegionAvail ().y < em * 19.f + side;
        const int   buttons = 2 + (low ? 1 : 0) + (problems.empty () ? 0 : 1);
        const float needed  = float(buttons) * (side + ImGui::GetStyle ().ItemSpacing.x);

        ImGui::SameLine ();
        ImGui::SetCursorScreenPos ({ corner.x + width - pad - needed, corner.y + pad });
        glass (needed - ImGui::GetStyle ().ItemSpacing.x);

        if (ui::icon_button ("arrange", Icon::list, Tint::violet, services.actions.get_help ("animation.arrange", "Arrange the states").c_str ())) arrange_layer ();
        ImGui::SameLine ();
        if (ui::icon_button ("fit", Icon::expand, Tint::teal, "See the whole graph")) needs_fit = true;

        if (low)
        {
            ImGui::SameLine ();
            if (ui::icon_button ("timeline", Icon::animation, Tint::yellow, "Events of the clips", timeline_open)) timeline_open = !timeline_open;
        }

        if (!problems.empty ())
        {
            ImGui::SameLine ();

            const std::string count = std::to_string (problems.size ()) + (problems.size () == 1 ? " problem" : " problems");

            if (ui::icon_button ("problems", Icon::warning, Tint::orange, count.c_str ())) ImGui::OpenPopup ("problems");

            if (ImGui::BeginPopup ("problems"))
            {
                for (std::size_t i = 0; i < problems.size (); ++i)
                {
                    ImGui::PushID (int(i));
                    if (ui::menu_item (Icon::warning, Tint::orange, problems[i].text.c_str ())) select_problem (problems[i]);
                    ImGui::PopID ();
                }

                ImGui::EndPopup ();
            }
        }

        ImGui::SetCursorScreenPos ({ corner.x, corner.y + side + pad * 2.f });
        ImGui::Dummy ({ 0.f, 0.f });
    }

    void Animation_View::select_problem (const Graph_Problem & problem)
    {
        if (problem.layer < 0 || std::size_t(problem.layer) >= graph->layers.size ()) return;

        layer  = std::size_t(problem.layer);
        choice = {};
        tab    = 2;

        const Graph::Layer & current = graph->layers[layer];

        if (problem.state >= 0 && std::size_t(problem.state) < current.states.size ()) choose_state (current.states[std::size_t(problem.state)].name, false);

        if (problem.transition >= 0 && std::size_t(problem.transition) < current.transitions.size ())
        {
            choose_arrow (current.transitions[std::size_t(problem.transition)].from, current.transitions[std::size_t(problem.transition)].to);
        }
    }

    // ------------------------------------------------------------------------
    // Layers and parameters

    void Animation_View::draw_values ()
    {
        const float em = ui::em ();

        if (ui::begin_card ("Layers", Icon::list, Tint::violet))
        {
            for (std::size_t i = 0; i < graph->layers.size (); ++i)
            {
                ImGui::PushID (int(i));

                const ImVec2 from = ImGui::GetCursorScreenPos ();
                const float  row  = ImGui::GetFrameHeight ();

                if (i == layer) ui::draw_chosen_row (*ImGui::GetWindowDrawList (), from, { from.x + ImGui::GetContentRegionAvail ().x, from.y + row }, Tint::violet, ImGui::GetStyle ().FrameRounding);

                ImGui::SetNextItemAllowOverlap ();

                if (ImGui::Selectable ("##layer", false, 0, { 0.f, row }))
                {
                    if (i != layer) { layer = i; choice = {}; needs_fit = true; any_moved = false; }
                }

                ImDrawList & list = *ImGui::GetWindowDrawList ();

                list.AddText ({ from.x + em * 0.7f, from.y + (row - ImGui::GetTextLineHeight ()) * 0.5f }, ui::color (ui::theme ().text), graph->layers[i].name.c_str ());

                // How much it covers the ones above it in the list.
                char percent [16];
                std::snprintf (percent, sizeof(percent), "%.0f%%", double(graph->layers[i].weight) * 100.0);

                const float width = ImGui::CalcTextSize (percent).x;

                list.AddText ({ from.x + ImGui::GetItemRectSize ().x - width - em * 0.5f, from.y + (row - ImGui::GetTextLineHeight ()) * 0.5f }, ui::color (i == layer ? glm::mix (ui::theme ().dim, ui::theme ().text, 0.45f) : ui::theme ().dim), percent);

                ImGui::PopID ();
            }

            if (ImGui::Button ("Add a layer", { -1.f, 0.f }))
            {
                std::vector< std::string > taken;
                for (const Graph::Layer & each : graph->layers) taken.push_back (each.name);

                Graph::Layer added;
                added.name   = free_name (taken, "Layer");
                added.first  = "Nothing";
                added.states = { { .name = "Nothing" } };

                graph->layers.push_back (std::move(added));
                layer  = graph->layers.size () - 1;
                choice = {};
                needs_fit = true;
                changed ();
            }

            ImGui::Spacing ();
        }

        ui::end_card ();

        if (ui::begin_card ("Parameters", Icon::velocity, Tint::blue))
        {
            std::string removed, renamed_from, renamed_to;

            for (std::size_t i = 0; i < graph->parameters.size (); ++i)
            {
                Graph::Parameter & parameter = graph->parameters[i];
                const int          kind      = int(parameter.kind);

                ImGui::PushID (int(i));

                const ImVec2 at = ImGui::GetCursorScreenPos ();

                ui::draw_icon (*ImGui::GetWindowDrawList (), kind_icons[kind], { at.x, at.y + (ImGui::GetFrameHeight () - em) * 0.5f }, em, ui::color (kind_tints[kind]));
                ImGui::Dummy    ({ em, ImGui::GetFrameHeight () });
                ImGui::SameLine (0.f, em * 0.3f);

                char name [64];
                std::snprintf (name, sizeof(name), "%s", parameter.name.c_str ());

                ImGui::SetNextItemWidth (std::max (ImGui::GetContentRegionAvail ().x * 0.5f, em * 4.f));
                ImGui::PushStyleColor   (ImGuiCol_FrameBg, 0);
                ImGui::InputText        ("##name", name, sizeof(name));
                ImGui::PopStyleColor    ();

                if (ImGui::IsItemDeactivatedAfterEdit () && name[0] && parameter.name != name) { renamed_from = parameter.name; renamed_to = name; }

                if (ImGui::BeginPopupContextItem ("parameter"))
                {
                    if (parameter.kind != Graph::Kind::trigger && ui::menu_item (Icon::save, Tint::green, "Start with the value it has now"))
                    {
                        parameter.value = value_of (parameter.name);
                        changed ();
                    }

                    if (ui::menu_item (Icon::trash, Tint::red, "Delete")) removed = parameter.name;

                    ImGui::EndPopup ();
                }

                ImGui::SetItemTooltip ("A %s. Right click for more.", kind_names[kind]);
                ImGui::SameLine ();

                float value = value_of (parameter.name);

                if (parameter.kind == Graph::Kind::number)
                {
                    ImGui::SetNextItemWidth (-FLT_MIN);
                    if (ImGui::DragFloat ("##value", &value, 0.05f, 0.f, 0.f, "%.2f")) set_value (parameter.name, value);
                }
                else if (parameter.kind == Graph::Kind::toggle)
                {
                    bool on = value != 0.f;
                    if (ImGui::Checkbox ("##value", &on)) set_value (parameter.name, on ? 1.f : 0.f);
                }
                else if (ui::big_button ("Fire", Icon::play, value != 0.f ? Tint::yellow : Tint::orange, { -FLT_MIN, 0.f }))
                {
                    set_value (parameter.name, 1.f);
                }

                ImGui::PopID ();
            }

            if (graph->parameters.empty ()) ui::hint ("Numbers, toggles and triggers that the arrows look at. A script sets them.");

            if (ImGui::Button ("Add a parameter", { -1.f, 0.f })) ImGui::OpenPopup ("kinds");

            if (ImGui::BeginPopup ("kinds"))
            {
                for (int kind = 0; kind < 3; ++kind)
                {
                    if (!ui::menu_item (kind_icons[kind], kind_tints[kind], kind_names[kind])) continue;

                    std::vector< std::string > taken;
                    for (const Graph::Parameter & each : graph->parameters) taken.push_back (each.name);

                    graph->parameters.push_back ({ free_name (taken, kind_names[kind]), Graph::Kind(kind) });
                    changed ();
                }

                ImGui::EndPopup ();
            }

            ImGui::Spacing ();

            if (!removed.empty ()) { remove_parameter (*graph, removed); changed (); }

            if (!renamed_to.empty () && std::ranges::none_of (graph->parameters, [&] (const Graph::Parameter & each) { return each.name == renamed_to; }))
            {
                rename_parameter (*graph, renamed_from, renamed_to);
                changed ();
            }
        }

        ui::end_card ();
    }

    // ------------------------------------------------------------------------
    // Keys

    void Animation_View::remove_chosen ()
    {
        if (!graph) return;

        if (choice.event_at >= 0.f)
        {
            std::erase_if (graph->events, [this] (const Graph::Event & event) { return event.clip == choice.event_clip && event.at == choice.event_at; });
            choice.event_at = -1.f;
        }
        else if (Graph::Layer * current = current_layer (); current && choice.arrow)
        {
            std::erase_if (current->transitions, [this] (const Graph::Transition & each) { return each.from == choice.from && each.to == choice.to; });
            choice.arrow = false;
        }
        else if (current && !choice.states.empty ())
        {
            for (const std::string & name : choice.states) remove_state (*graph, layer, name);
            choice.states.clear ();
        }
        else return;

        changed ();
    }

    void Animation_View::duplicate_chosen ()
    {
        Graph::Layer * current = current_layer ();

        if (!current || choice.states.empty ()) return;

        std::vector< std::string > made;

        for (const std::string & name : choice.states)
        {
            const Graph::State * state = find_state (name);

            if (!state) continue;

            std::vector< std::string > taken;
            for (const Graph::State & each : current->states) taken.push_back (each.name);

            Graph::State copy = *state;
            copy.name   = free_name (taken, name);
            copy.place += glm::vec2(2.f, 2.f);

            made.push_back (copy.name);
            current->states.push_back (std::move(copy));
        }

        choice.states = std::move(made);
        changed ();
    }

    void Animation_View::choose_all ()
    {
        choice = {};

        if (const Graph::Layer * current = current_layer ()) for (const Graph::State & state : current->states) choice.states.push_back (state.name);
    }

    void Animation_View::arrange_layer ()
    {
        Graph::Layer * current = current_layer ();

        if (!current) return;

        arrange (*current);

        any_moved = false;
        needs_fit = true;
        ui::mark_touched ();
    }

}
