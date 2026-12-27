// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The character of the animation window, and the events of its clips on a line of time.

#include "Animation_View.hpp"

#include "Thumbnails.hpp"
#include "Widgets.hpp"
#include "animation/Skeleton.hpp"
#include "ecs/Registry.hpp"
#include "resources/Resource_Manager.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>

namespace engine
{

    namespace
    {

        constexpr float step_seconds = 1.f / 30.f;

    }

    void Animation_View::update_preview (float delta_time)
    {
        const std::shared_ptr< const Model > model = find_model ();

        if (!model || !graph->problem.empty () || graph->layers.empty () || model->skeleton.joints.empty ())
        {
            binding.reset ();
            solo_binding.reset ();
            return;
        }

        watch = keep_valid (watch, *graph, model.get ());

        if (!binding || bound_model != model || bound_version != graph->version)
        {
            binding       = bind_graph (graph, model);
            bound_model   = model;
            bound_version = graph->version;
        }

        const float step  = playing ? std::min (delta_time, 0.1f) : 0.f;
        const bool  alone = watch.kind != Preview_Choice::Kind::graph;

        // Also standing still: a changed value or graph is seen at once.
        player.advance (*binding, alone ? 0.f : step, told);

        if (alone)
        {
            if (!solo_binding || solo_of != watch || solo_version != graph->version || solo_model != model)
            {
                solo_graph          = std::make_shared< Graph >(graph_to_play (*graph, watch));
                solo_graph->version = ++solo_stamp;
                solo_binding        = bind_graph (solo_graph, model);
                solo_of             = watch;
                solo_version        = graph->version;
                solo_model          = model;
            }

            // A blend looks at the same values as the rest of the window.
            for (const Graph::Parameter & each : solo_graph->parameters)
            {
                if (each.kind == Graph::Kind::number) solo.set (*solo_graph, each.name, value_of (each.name));
            }

            solo.advance (*solo_binding, step, told);
        }

        told.clear ();
    }

    void Animation_View::draw_preview (float height)
    {
        const std::shared_ptr< const Model > model = find_model ();

        const float width = ImGui::GetContentRegionAvail ().x;

        Pose                      pose;
        Animation_Preview::Figure figure;
        Material                  material;

        if (model && binding)
        {
            pose = model->skeleton.rest;

            const Animator * animator = is_running () ? watched_animator () : nullptr;

            if      (watch.kind != Preview_Choice::Kind::graph) { if (solo_binding) solo.make_pose (*solo_binding, pose); }
            else if (animator && animator->binding)             animator->player.make_pose (*animator->binding, pose);
            else                                                player.make_pose (*binding, pose);

            try
            {
                const Mesh_Renderer * mesh_renderer = services.registry.valid (watched) ? services.registry.try_get< Mesh_Renderer >(watched) : nullptr;

                material = mesh_renderer && mesh_renderer->material ? *mesh_renderer->material : Thumbnails::material_of_model (services.resources, graph->model);

                figure.model       = model.get ();
                figure.mesh        = services.resources.mesh (graph->model).get ();
                figure.material    = &material;
                figure.pose        = &pose;
                figure.bones_shown = shows_bones;

                if (const Graph::Layer * current = current_layer (); current && !current->bones.empty ())
                {
                    const Skeleton & skeleton = model->skeleton;

                    figure.marked.assign (skeleton.parents.size (), 0.f);

                    for (std::size_t i = 0; i < skeleton.parents.size (); ++i)
                    {
                        const int  parent = skeleton.parents[i];
                        const bool named  = i < skeleton.names.size () && std::ranges::count (current->bones, skeleton.names[i]) != 0;

                        figure.marked[i] = named || (parent >= 0 && figure.marked[std::size_t(parent)] > 0.f) ? 1.f : 0.f;
                    }
                }
            }
            catch (const std::exception & ) {}
        }

        const bool   alone = watch.kind != Preview_Choice::Kind::graph;
        const bool   game  = shows_game ();
        const ImVec2 from  = ImGui::GetCursorScreenPos ();

        if (figure.model) preview.draw (services, figure, { width, height });
        else
        {
            ImGui::Dummy ({ width, height });
            ImGui::GetWindowDrawList ()->AddRectFilled (from, { from.x + width, from.y + height }, ui::color (ui::theme ().deep), ImGui::GetStyle ().ChildRounding);
            ImGui::GetWindowDrawList ()->AddText ({ from.x + ui::em (), from.y + height * 0.5f - ui::em () * 0.5f }, ui::color (ui::theme ().dim), "No model to show");
        }

        // What is being played, in words, over the image.
        {
            const float       em   = ui::em ();
            const std::string what = what_is_played (watch) + (game ? " (the game)" : "");
            const ImVec2      size = ui::bold ()->CalcTextSizeA (em, FLT_MAX, 0.f, what.c_str ());
            const ImVec2      at (from.x + em * 0.4f, from.y + em * 0.4f);
            const ImVec2      most (std::min (at.x + size.x + em * 1.f, from.x + width - em * 0.4f), at.y + size.y + em * 0.3f);
            const Tint        tint = watch.kind == Preview_Choice::Kind::clip ? Tint::blue : watch.kind == Preview_Choice::Kind::state ? Tint::teal : Tint::pink;
            ImDrawList &      list = *ImGui::GetWindowDrawList ();
            const ImVec4      clip (at.x, at.y, most.x - em * 0.3f, most.y);

            ui::draw_melted (list, at, most, tint, (most.y - at.y) * 0.5f, ImDrawFlags_RoundCornersAll);
            list.AddText    (ui::bold (), em, { at.x + em * 0.5f, at.y + em * 0.15f }, ui::color (choose_text_color (ui::theme ().get (tint))), what.c_str (), nullptr, 0.f, &clip);
        }

        // The character of the game is not moved from here: only looked at.
        ImGui::BeginDisabled (game);

        if (ui::icon_button ("play", playing ? Icon::pause : Icon::play, Tint::green, playing ? "Pause the preview" : "Play the preview"))
        {
            playing = !playing;
        }

        ImGui::SameLine ();

        if (ui::icon_button ("step", Icon::step, Tint::yellow, "One frame"))
        {
            playing = false;

            if (const auto & used = alone ? solo_binding : binding) shown_player ().advance (*used, step_seconds, told);
        }

        ImGui::EndDisabled ();
        ImGui::SameLine ();
        if (ui::icon_button ("bones", Icon::person, Tint::violet, "Bones; the ones of the chosen layer are marked", shows_bones)) shows_bones = !shows_bones;
        ImGui::BeginDisabled (game);

        // Scrub what is playing.

        ImGui::SameLine ();

        const std::size_t index   = alone ? 0 : layer;
        const auto &      moments = shown_player ().get_moments ();

        float phase = index < moments.size () ? moments[index].phase : 0.f;

        ImGui::SetNextItemWidth (-FLT_MIN);

        if (ImGui::SliderFloat ("##phase", &phase, 0.f, 1.f, "%.2f"))
        {
            playing = false;
            shown_player ().set_phase (index, phase);
        }

        ImGui::SetItemTooltip ("Where it is, from the start to the end");
        ImGui::EndDisabled    ();
    }

    void Animation_View::draw_timeline (const glm::vec2 & size)
    {
        const std::shared_ptr< const Model > model = find_model ();

        const float em = ui::em ();

        ImGui::PushStyleColor (ImGuiCol_ChildBg, ui::color (ui::tone (ui::theme ().get (Tint::yellow), 0.05f)));
        ImGui::BeginChild     ("timeline", { size.x, size.y }, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleColor  ();

        if (!model || model->clips.empty ())
        {
            ui::hint ("The events of the clips are placed here.");
            ImGui::EndChild ();
            return;
        }

        // The line shows the clip of what is played, unless one of its events is being worked on.
        const bool                      alone  = watch.kind != Preview_Choice::Kind::graph;
        const Animation_Player::Moment * moment = nullptr;

        if (const auto & moments = shown_player ().get_moments (); (alone ? 0 : layer) < moments.size ()) moment = &moments[alone ? 0 : layer];

        const Graph::State * playing_state = nullptr;

        if (moment)
        {
            const auto & layers = alone ? solo_graph->layers : graph->layers;

            for (const Graph::State & state : layers[alone ? 0 : layer].states) if (state.name == moment->name) playing_state = &state;
        }

        if (!drags_event && choice.event_at < 0.f && !ImGui::IsPopupOpen ("event"))
        {
            if (playing_state && !playing_state->clips.empty ())
            {
                const float value = playing_state->parameter.empty () ? 0.f : value_of (playing_state->parameter);

                timeline_clip = heaviest_clip (*playing_state, value);
            }
        }

        const Animation_Clip * clip = model->find_clip (timeline_clip);

        if (!clip)
        {
            clip          = &model->clips.front ();
            timeline_clip = clip->name;
        }

        ui::icon_text (Icon::animation, Tint::yellow, "Events of");
        ImGui::SameLine ();
        ImGui::SetNextItemWidth (em * 10.f);

        if (ImGui::BeginCombo ("##clip", timeline_clip.c_str ()))
        {
            for (const Animation_Clip & each : model->clips)
            {
                if (ImGui::Selectable (each.name.c_str (), each.name == timeline_clip))
                {
                    timeline_clip = each.name;
                    play_in_preview ({ Preview_Choice::Kind::clip, {}, each.name });
                }
            }

            ImGui::EndCombo ();
        }

        if (size.x > em * 52.f)
        {
            ImGui::SameLine ();
            ImGui::TextDisabled ("Double click the line to add one. A script receives it by its name.");
        }

        // The line.

        const ImVec2 from   = ImGui::GetCursorScreenPos ();
        const float  width  = ImGui::GetContentRegionAvail ().x;
        const float  height = std::max (ImGui::GetContentRegionAvail ().y, em * 3.f);
        const float  margin = em;
        const float  whole  = std::max (width - margin * 2.f, 1.f);

        ImGui::InvisibleButton ("line", { width, height });

        const ImGuiIO & io      = ImGui::GetIO ();
        const bool      hovered = ImGui::IsItemHovered ();

        const auto x_of = [&] (float at) { return from.x + margin + at * whole; };

        const float mouse_at = std::clamp ((io.MousePos.x - from.x - margin) / whole, 0.f, 1.f);
        const auto  snapped  = [&] (float at) { return io.KeyAlt ? at : std::round (at * 100.f) / 100.f; };

        ImDrawList & list = *ImGui::GetWindowDrawList ();

        const float base = from.y + height - em * 1.1f;

        list.AddRectFilled (from, { from.x + width, base }, ui::color (ui::theme ().deep), ImGui::GetStyle ().FrameRounding);

        for (int i = 0; i <= 10; ++i)
        {
            const float x = x_of (float(i) / 10.f);

            list.AddLine ({ x, base - em * (i % 5 ? 0.35f : 0.7f) }, { x, base }, ui::color (ui::theme ().dim, 0.6f), ui::px (1.f));

            if (i % 2 && width < em * 50.f) continue;

            char text [16];
            std::snprintf (text, sizeof(text), "%.2f s", double(clip->duration * float(i) / 10.f));

            const float text_width = ImGui::CalcTextSize (text).x * 0.8f;

            list.AddText (ImGui::GetFont (), em * 0.8f, { std::clamp (x - text_width * 0.5f, from.x, from.x + width - text_width), base + em * 0.15f }, ui::color (ui::theme ().dim), text);
        }

        // Events, as flags.

        float over_at = -1.f;

        for (const Graph::Event & event : graph->events)
        {
            if (event.clip != timeline_clip) continue;

            const float x    = x_of (event.at);
            const float text = ImGui::CalcTextSize (event.name.c_str ()).x * 0.8f;

            if (hovered && io.MousePos.x >= x - em * 0.3f && io.MousePos.x <= x + em * 0.7f) over_at = event.at;

            const bool chosen = choice.event_clip == event.clip && choice.event_at == event.at;

            const ImU32 flag = ui::color (chosen ? ui::theme ().accent : ui::theme ().get (Tint::yellow));
            const float top  = from.y + em * 0.15f;

            list.AddLine       ({ x, top }, { x, base }, flag, ui::px (chosen ? 3.f : 2.f));
            list.AddRectFilled ({ x, top }, { x + std::min (text + em * 0.5f, em * 5.f), top + em * 1.05f }, flag, em * 0.25f, ImDrawFlags_RoundCornersRight);

            const ImVec4 clip_rect (x, top, x + em * 5.f, top + em * 1.1f);

            list.AddText (ImGui::GetFont (), em * 0.8f, { x + em * 0.25f, top + em * 0.1f }, ui::color (choose_text_color (chosen ? ui::theme ().accent : ui::theme ().get (Tint::yellow))),
                          event.name.c_str (), nullptr, 0.f, &clip_rect);
        }

        // Where the preview is.

        float head = -1.f, head_offset = 0.f;

        if (moment && playing_state)
        {
            for (const Graph::Clip_Place & place : playing_state->clips)
            {
                if (place.clip != timeline_clip) continue;

                head_offset = place.offset;
                head        = moment->phase + place.offset - std::floor (moment->phase + place.offset);
            }
        }

        if (head >= 0.f)
        {
            list.AddLine           ({ x_of (head), from.y }, { x_of (head), base }, ui::color (ui::theme ().text), ui::px (1.5f));
            list.AddTriangleFilled ({ x_of (head) - em * 0.35f, base }, { x_of (head) + em * 0.35f, base }, { x_of (head), base - em * 0.5f }, ui::color (ui::theme ().text));
        }

        // Mouse.

        if (ImGui::IsItemActivated ())
        {
            ImGui::SetWindowFocus ();

            if (over_at >= 0.f)
            {
                choice            = {};
                choice.event_clip = timeline_clip;
                choice.event_at   = over_at;
                drags_event       = true;

                if (ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left))
                {
                    renamed_at  = over_at;
                    drags_event = false;

                    for (const Graph::Event & event : graph->events)
                    {
                        if (event.clip == timeline_clip && event.at == over_at) renamed_event = event.name;
                    }

                    ImGui::OpenPopup ("event");
                }
            }
            else if (ImGui::IsMouseDoubleClicked (ImGuiMouseButton_Left))
            {
                const float at = snapped (mouse_at);

                graph->events.push_back ({ timeline_clip, at, "step" });
                choice            = {};
                choice.event_clip = timeline_clip;
                choice.event_at   = at;
                changed ();
            }
            else choice.event_at = -1.f;
        }

        if (ImGui::IsItemActive ())
        {
            if (drags_event && ImGui::IsMouseDragging (ImGuiMouseButton_Left))
            {
                for (Graph::Event & event : graph->events)
                {
                    if (event.clip != choice.event_clip || event.at != choice.event_at) continue;

                    if (const float at = snapped (mouse_at); at != event.at)
                    {
                        event.at = choice.event_at = at;
                        changed ();
                    }

                    break;
                }
            }
            else if (!drags_event)
            {
                // A clip that is not being played is played first; the game is left to itself.
                if (head < 0.f || shows_game ()) play_in_preview ({ Preview_Choice::Kind::clip, {}, timeline_clip });
                else shown_player ().set_phase (alone ? 0 : layer, mouse_at - head_offset - std::floor (mouse_at - head_offset));

                playing = false;
            }
        }
        else drags_event = false;

        if (ImGui::BeginPopup ("event"))
        {
            char name [64];
            std::snprintf (name, sizeof(name), "%s", renamed_event.c_str ());

            if (ImGui::IsWindowAppearing ()) ImGui::SetKeyboardFocusHere ();

            ImGui::SetNextItemWidth (em * 10.f);

            const bool entered = ImGui::InputText ("##event", name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);

            if (entered && name[0])
            {
                for (Graph::Event & event : graph->events)
                {
                    if (event.clip == timeline_clip && event.at == renamed_at) { event.name = name; changed (); break; }
                }

                ImGui::CloseCurrentPopup ();
            }

            ImGui::EndPopup ();
        }

        ImGui::EndChild ();
    }

}
