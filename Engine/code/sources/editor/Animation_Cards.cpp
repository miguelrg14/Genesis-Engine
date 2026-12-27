// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The cards of the animation window: a state, an arrow, or the layer and what belongs to the graph.

#include "Animation_View.hpp"

#include "Look.hpp"
#include "Widgets.hpp"
#include "editor/Asset_Files.hpp"
#include "resources/Resource_Manager.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engine
{

    namespace
    {

        using Graph = Animation_Graph;

        constexpr const char * test_names[] = { "is over", "is under", "is on", "is off" };

        /// A list of names to choose one. True when another one is chosen.
        bool choose (const char * id, std::string & current, const std::vector< std::string > & names, const char * none = nullptr)
        {
            bool changed = false;

            if (ImGui::BeginCombo (id, current.empty () && none ? none : current.c_str ()))
            {
                if (none && ImGui::Selectable (none, current.empty ())) { changed = !current.empty (); current.clear (); }

                for (const std::string & name : names)
                {
                    if (ImGui::Selectable (name.c_str (), name == current)) { changed = name != current; current = name; }
                }

                ImGui::EndCombo ();
            }

            return changed;
        }

        std::vector< std::string > clips_of (const Model * model)
        {
            std::vector< std::string > names;
            if (model) for (const Animation_Clip & clip : model->clips) names.push_back (clip.name);
            return names;
        }

        std::vector< std::string > bones_of (const Model * model)
        {
            std::vector< std::string > names;
            if (model) for (const std::string & name : model->skeleton.names) if (!name.empty ()) names.push_back (name);
            return names;
        }

        std::vector< std::string > parameters_of (const Graph & graph, bool numbers_only)
        {
            std::vector< std::string > names;
            for (const Graph::Parameter & each : graph.parameters) if (!numbers_only || each.kind == Graph::Kind::number) names.push_back (each.name);
            return names;
        }

    }

    // What the preview plays, always in sight: the whole graph or one clip; a state is chosen in the
    // canvas and listed while it plays. The clips are dragged from here to make states.
    void Animation_View::draw_play_strip ()
    {
        const std::shared_ptr< const Model > model = find_model ();

        struct Chip { Preview_Choice choice; std::string name, length; Icon icon; Tint tint; };

        std::vector< Chip > chips { { {}, "Whole graph", {}, Icon::animation, Tint::pink } };

        if (watch.kind == Preview_Choice::Kind::state) chips.push_back ({ watch, what_is_played (watch), {}, Icon::target, Tint::teal });

        if (model) for (const Animation_Clip & clip : model->clips)
        {
            char seconds [16];
            std::snprintf (seconds, sizeof(seconds), "%.2f s", double(clip.duration));

            chips.push_back ({ { Preview_Choice::Kind::clip, {}, clip.name }, clip.name, seconds, Icon::play, Tint::blue });
        }

        const float em      = ui::em ();
        const float height  = ImGui::GetFrameHeight ();
        const float spacing = ImGui::GetStyle ().ItemSpacing.x;

        const auto width_of = [&] (const Chip & chip)
        {
            return ImGui::CalcTextSize (chip.name.c_str ()).x + em * 2.6f + (chip.length.empty () ? 0.f : ImGui::CalcTextSize (chip.length.c_str ()).x + em * 0.6f);
        };

        const float label = ImGui::CalcTextSize ("Play").x + spacing * 2.f;
        const float room  = ImGui::GetContentRegionAvail ().x - label - ImGui::GetStyle ().ScrollbarSize;

        // A model with many clips fills two rows, and the rest is under them.
        int   rows = 1;
        float used = 0.f;

        for (const Chip & chip : chips)
        {
            const float width = width_of (chip);

            if (used > 0.f && used + spacing + width > room) { ++rows; used = width; }
            else used += (used > 0.f ? spacing : 0.f) + width;
        }

        const float line = height + ImGui::GetStyle ().ItemSpacing.y;

        ImGui::AlignTextToFramePadding ();
        ImGui::TextDisabled ("Play");
        ImGui::SameLine     (0.f, spacing * 2.f);
        ImGui::BeginChild   ("play", { 0.f, line * float(std::min (rows, 2)) - ImGui::GetStyle ().ItemSpacing.y });

        ImDrawList & list = *ImGui::GetWindowDrawList ();

        used = 0.f;

        for (std::size_t i = 0; i < chips.size (); ++i)
        {
            const Chip & chip  = chips[i];
            const float  width = width_of (chip);

            if (used > 0.f && used + spacing + width <= room) { ImGui::SameLine (); used += spacing + width; }
            else used = width;

            const ImVec2 from   = ImGui::GetCursorScreenPos ();
            const ImVec2 to     = { from.x + width, from.y + height };
            const bool   chosen = chip.choice == watch;

            ImGui::PushID (int(i));

            const bool pressed = ImGui::InvisibleButton ("chip", { width, height });
            const bool over    = ImGui::IsItemHovered ();

            if (chip.choice.kind == Preview_Choice::Kind::clip && ImGui::BeginDragDropSource ())
            {
                ImGui::SetDragDropPayload ("ANIMATION_CLIP", chip.name.c_str (), chip.name.size () + 1);
                ImGui::TextUnformatted    (chip.name.c_str ());
                ImGui::EndDragDropSource  ();
            }
            else if (chip.choice.kind == Preview_Choice::Kind::clip) ImGui::SetItemTooltip ("Watch this clip alone, or drag it to the graph to make a state");
            else if (chip.choice.kind == Preview_Choice::Kind::graph) ImGui::SetItemTooltip ("The graph with its arrows, moved by the parameters. Click a state to watch it alone.");

            ImGui::PopID ();

            if (chosen) ui::draw_melted (list, from, to, chip.tint, height * 0.5f, ImDrawFlags_RoundCornersAll);
            else        list.AddRectFilled (from, to, ui::color (ui::tone (ui::theme ().get (chip.tint), over ? 0.32f : 0.18f)), height * 0.5f);

            const ImU32 text = chosen ? ui::color (choose_text_color (ui::theme ().get (chip.tint))) : ui::color (ui::theme ().text);
            const float y    = from.y + (height - ImGui::GetTextLineHeight ()) * 0.5f;

            ui::draw_icon (list, chip.icon, { from.x + em * 0.7f, from.y + (height - em) * 0.5f }, em, chosen ? text : ui::color (chip.tint));
            list.AddText  ({ from.x + em * 2.f, y }, text, chip.name.c_str ());

            if (!chip.length.empty ())
            {
                list.AddText ({ to.x - ImGui::CalcTextSize (chip.length.c_str ()).x - em * 0.7f, y }, chosen ? text : ui::color (ui::theme ().dim), chip.length.c_str ());
            }

            if (pressed) play_in_preview (chip.choice);
        }

        ImGui::EndChild ();
    }

    void Animation_View::draw_details ()
    {
        if (choice.states.size () == 1)
        {
            if (Graph::State * state = find_state (choice.states.front ())) { draw_state_card (*state); return; }
        }

        if (choice.arrow) { draw_arrow_cards (); return; }

        if (choice.states.size () > 1)
        {
            if (ui::begin_card ("Several states", Icon::list, Tint::teal))
            {
                ImGui::Text ("%d states chosen", int(choice.states.size ()));
                ui::hint    ("They move together. Ctrl+D duplicates them and Del deletes them.");
                ImGui::Spacing ();
            }

            ui::end_card ();
            return;
        }

        draw_layer_cards ();
    }

    void Animation_View::draw_state_card (Graph::State & state)
    {
        const std::shared_ptr< const Model > model = find_model ();

        Graph::Layer & current = *current_layer ();

        const Tint tint = state.clips.empty () ? Tint::violet : state.clips.size () == 1 ? Tint::blue : Tint::teal;

        // The id stays when the name changes.
        if (ui::begin_card ((state.name + "###state").c_str (), Icon::animation, tint))
        {
            const float em = ui::em ();

            if (current.first == state.name) ui::icon_text (Icon::play, Tint::green, "The layer starts here");
            else if (ImGui::Button ("Start here", { -1.f, 0.f })) { current.first = state.name; changed (); }

            // Clips.

            const std::vector< std::string > clips = clips_of (model.get ());

            const bool several = state.clips.size () > 1;
            int        removed = -1;

            for (std::size_t i = 0; i < state.clips.size (); ++i)
            {
                Graph::Clip_Place & place = state.clips[i];

                ImGui::PushID (int(i));

                ImGui::SetNextItemWidth (-ImGui::GetFrameHeight () - ImGui::GetStyle ().ItemSpacing.x);
                if (choose ("##clip", place.clip, clips)) changed ();

                ImGui::SameLine ();
                if (ui::icon_button ("remove", Icon::trash, Tint::red, "Take the clip out")) removed = int(i);

                if (several)
                {
                    ui::property ("At", 6.f);
                    ImGui::SetNextItemWidth (-FLT_MIN);
                    if (ImGui::DragFloat ("##at", &place.at, 0.05f, 0.f, 0.f, "%.2f")) changed ();
                    ImGui::SetItemTooltip ("The value of the parameter where only this clip plays");

                    ui::property ("Offset", 6.f);
                    ImGui::SetNextItemWidth (-FLT_MIN);
                    if (ImGui::SliderFloat ("##offset", &place.offset, 0.f, 1.f, "%.2f")) changed ();
                    ImGui::SetItemTooltip ("The part of the clip where the state begins, so that the feet go in step");
                }

                ImGui::PopID ();
            }

            if (removed >= 0) { state.clips.erase (state.clips.begin () + removed); changed (); }

            std::string added;

            ImGui::SetNextItemWidth (-FLT_MIN);

            if (ImGui::BeginCombo ("##add", state.clips.empty () ? "Choose a clip" : "Blend with another clip"))
            {
                for (const std::string & clip : clips) if (ImGui::Selectable (clip.c_str ())) added = clip;
                ImGui::EndCombo ();
            }

            if (!added.empty ())
            {
                const float at = state.clips.empty () ? 0.f : state.clips.back ().at + 1.f;

                state.clips.push_back ({ added, at });
                changed ();
            }

            if (state.clips.size () > 1)
            {
                ui::property ("Chosen by", 7.f);
                ImGui::SetNextItemWidth (-FLT_MIN);
                if (choose ("##parameter", state.parameter, parameters_of (*graph, true), "none")) changed ();

                // Where each clip is, and where the value is now.

                float least = state.clips.front ().at, most = least;

                for (const Graph::Clip_Place & place : state.clips) { least = std::min (least, place.at); most = std::max (most, place.at); }

                const float  value = state.parameter.empty () ? 0.f : value_of (state.parameter);
                const float  span  = std::max (most - least, 1e-3f);
                const ImVec2 from  = ImGui::GetCursorScreenPos ();
                const float  width = ImGui::GetContentRegionAvail ().x;

                ImGui::Dummy ({ width, em * 3.f });

                ImDrawList & list   = *ImGui::GetWindowDrawList ();
                const float  margin = em;
                const float  base   = from.y + em * 1.6f;

                const auto x_of = [&] (float at) { return from.x + margin + (at - least) / span * (width - margin * 2.f); };

                ui::draw_fade (list, { from.x, from.y }, { from.x + width, from.y + em * 1.6f }, ui::tone (ui::theme ().get (Tint::teal), 0.30f),
                               ui::tone (ui::theme ().get (Tint::violet), 0.30f), ImGui::GetStyle ().FrameRounding, ImDrawFlags_RoundCornersAll);

                for (const Graph::Clip_Place & place : state.clips)
                {
                    const float x = x_of (place.at);

                    list.AddTriangleFilled ({ x, from.y + em * 0.3f }, { x - em * 0.55f, base - em * 0.15f }, { x + em * 0.55f, base - em * 0.15f }, ui::color (Tint::teal));

                    const float text = ImGui::CalcTextSize (place.clip.c_str ()).x * 0.85f;

                    list.AddText (ImGui::GetFont (), em * 0.85f, { std::clamp (x - text * 0.5f, from.x, from.x + width - text), base + em * 0.15f },
                                  ui::color (ui::theme ().dim), place.clip.c_str ());
                }

                const float now = std::clamp (x_of (value), from.x + 1.f, from.x + width - 1.f);

                list.AddLine ({ now, from.y }, { now, base }, ui::color (Tint::yellow), ui::px (2.f));
            }

            ui::property ("Speed", 6.f);
            ImGui::SetNextItemWidth (-FLT_MIN);
            if (ImGui::DragFloat ("##speed", &state.speed, 0.01f, 0.f, 20.f, "%.2f")) changed ();

            ui::property ("Speed times", 7.f);
            ImGui::SetNextItemWidth (-FLT_MIN);
            if (choose ("##speed_parameter", state.speed_parameter, parameters_of (*graph, true), "1")) changed ();

            if (ui::toggle ("Loops", state.loops)) changed ();

            ImGui::Spacing ();
        }

        ui::end_card ();
    }

    void Animation_View::draw_arrow_cards ()
    {
        Graph::Layer & current = *current_layer ();

        const std::string title = (choice.from.empty () ? std::string("Any state") : choice.from) + " to " + choice.to;

        if (ui::begin_card ((title + "###arrow").c_str (), Icon::right, choice.from.empty () ? Tint::orange : Tint::teal))
        {
            int removed = -1, number = 0;

            for (std::size_t i = 0; i < current.transitions.size (); ++i)
            {
                Graph::Transition & transition = current.transitions[i];

                if (transition.from != choice.from || transition.to != choice.to) continue;

                ImGui::PushID (int(i));

                if (number++) { ImGui::Separator (); ImGui::TextDisabled ("Or else, when:"); }

                ui::property ("Fade", 6.f);
                ImGui::SetNextItemWidth (-FLT_MIN);
                if (ImGui::DragFloat ("##fade", &transition.fade, 0.005f, 0.f, 5.f, "%.2f s")) changed ();

                bool waits = transition.after >= 0.f;

                if (ui::toggle ("Wait for the clip", waits)) { transition.after = waits ? 1.f : -1.f; changed (); }

                if (waits)
                {
                    ui::property ("Clips played", 6.f);
                    ImGui::SetNextItemWidth (-FLT_MIN);
                    if (ImGui::DragFloat ("##after", &transition.after, 0.01f, 0.f, 20.f, "%.2f")) changed ();
                }

                int gone = -1;

                for (std::size_t c = 0; c < transition.conditions.size (); ++c)
                {
                    Graph::Condition & condition = transition.conditions[c];

                    ImGui::PushID (int(c));
                    ImGui::Spacing ();

                    const float width = ImGui::GetContentRegionAvail ().x - ImGui::GetFrameHeight () - ImGui::GetStyle ().ItemSpacing.x;

                    ImGui::SetNextItemWidth (width);

                    Graph::Kind kind = Graph::Kind::number;

                    if (choose ("##parameter", condition.parameter, parameters_of (*graph, false)))
                    {
                        for (const Graph::Parameter & each : graph->parameters)
                        {
                            if (each.name != condition.parameter) continue;

                            condition.test  = each.kind == Graph::Kind::number ? Graph::Test::greater : Graph::Test::on;
                            condition.value = 0.f;
                        }

                        changed ();
                    }

                    for (const Graph::Parameter & each : graph->parameters) if (each.name == condition.parameter) kind = each.kind;

                    ImGui::SameLine ();
                    if (ui::icon_button ("remove", Icon::trash, Tint::red, "Delete the condition")) gone = int(c);

                    const int first = kind == Graph::Kind::number ? 0 : 2;
                    const int last  = kind == Graph::Kind::number ? 1 : kind == Graph::Kind::toggle ? 3 : 2;

                    ImGui::SetNextItemWidth (kind == Graph::Kind::number ? width * 0.55f : width);

                    if (ImGui::BeginCombo ("##test", test_names[int(condition.test)]))
                    {
                        for (int test = first; test <= last; ++test)
                        {
                            if (ImGui::Selectable (test_names[test], int(condition.test) == test)) { condition.test = Graph::Test(test); changed (); }
                        }

                        ImGui::EndCombo ();
                    }

                    if (kind == Graph::Kind::number)
                    {
                        ImGui::SameLine ();
                        ImGui::SetNextItemWidth (width * 0.45f - ImGui::GetStyle ().ItemSpacing.x);
                        if (ImGui::DragFloat ("##value", &condition.value, 0.05f, 0.f, 0.f, "%.2f")) changed ();
                    }

                    ImGui::PopID ();
                }

                if (gone >= 0) { transition.conditions.erase (transition.conditions.begin () + gone); changed (); }

                if (transition.conditions.empty () && !waits) ui::hint ("It has no condition: it is taken at once.");

                if (!graph->parameters.empty () && ImGui::Button ("Add a condition", { -1.f, 0.f }))
                {
                    const Graph::Parameter & parameter = graph->parameters.front ();

                    transition.conditions.push_back ({ parameter.name, parameter.kind == Graph::Kind::number ? Graph::Test::greater : Graph::Test::on });
                    changed ();
                }

                if (ImGui::Button ("Delete this arrow", { -1.f, 0.f })) removed = int(i);

                ImGui::PopID ();
            }

            if (removed >= 0) { current.transitions.erase (current.transitions.begin () + removed); changed (); }

            ImGui::Spacing ();
        }

        ui::end_card ();
    }

    void Animation_View::draw_layer_cards ()
    {
        const std::shared_ptr< const Model > model = find_model ();

        Graph::Layer * current = current_layer ();

        if (ui::begin_card ("Model", Icon::animation, Tint::pink))
        {
            std::vector< std::string > models;

            for (const Asset_Entry & entry : list_entries (services.resources.get_root ()))
            {
                const std::string & path = entry.path;
                if (!entry.is_folder && (path.ends_with (".glb") || path.ends_with (".gltf"))) models.push_back (path);
            }

            ImGui::SetNextItemWidth (-FLT_MIN);

            std::string chosen = graph->model;

            if (choose ("##model", chosen, models)) { graph->model = chosen; changed (); }

            ui::hint ("Whose clips and bones the graph uses.");
            ImGui::Spacing ();
        }

        ui::end_card ();

        if (!current) return;

        if (ui::begin_card ("Layer", Icon::list, Tint::violet))
        {
            char name [64];
            std::snprintf (name, sizeof(name), "%s", current->name.c_str ());

            ui::property ("Name", 8.f);
            ImGui::SetNextItemWidth (-FLT_MIN);
            ImGui::InputText ("##name", name, sizeof(name));

            if (ImGui::IsItemDeactivatedAfterEdit () && name[0] && std::ranges::none_of (graph->layers, [&] (const Graph::Layer & each) { return each.name == name; }))
            {
                if (watch.layer == current->name) watch.layer = solo_of.layer = name;
                current->name = name;
                changed ();
            }

            ui::property ("Weight", 6.f);
            ImGui::SetNextItemWidth (-FLT_MIN);
            if (ImGui::SliderFloat ("##weight", &current->weight, 0.f, 1.f, "%.2f")) changed ();

            ui::property ("Weight times", 7.f);
            ImGui::SetNextItemWidth (-FLT_MIN);
            if (choose ("##weight_parameter", current->weight_parameter, parameters_of (*graph, true), "1")) changed ();

            // The bones it moves. One that is checked takes all the ones under it.

            if (model && ImGui::TreeNodeEx ("Bones", ImGuiTreeNodeFlags_SpanAvailWidth))
            {
                ui::hint (current->bones.empty () ? "None checked: the whole body." : "Only the checked ones, with all under them.");

                const Skeleton & skeleton = model->skeleton;

                for (std::size_t i = 0; i < skeleton.names.size (); ++i)
                {
                    const std::string & bone = skeleton.names[i];

                    if (bone.empty ()) continue;

                    int  depth  = 0;
                    bool under  = false;

                    for (int parent = skeleton.parents[i]; parent >= 0; parent = skeleton.parents[std::size_t(parent)])
                    {
                        ++depth;
                        under = under || std::ranges::count (current->bones, skeleton.names[std::size_t(parent)]) != 0;
                    }

                    bool on = under || std::ranges::count (current->bones, bone) != 0;

                    ImGui::PushID        (int(i));
                    ImGui::SetCursorPosX (ImGui::GetCursorPosX () + float(std::min (depth, 8)) * ui::em () * 0.5f);
                    ImGui::BeginDisabled (under);

                    if (ImGui::Checkbox (bone.c_str (), &on))
                    {
                        if (on) current->bones.push_back (bone);
                        else    std::erase (current->bones, bone);
                        changed ();
                    }

                    ImGui::EndDisabled ();
                    ImGui::PopID       ();
                }

                ImGui::TreePop ();
            }

            if (graph->layers.size () > 1 && ImGui::Button ("Delete the layer", { -1.f, 0.f }))
            {
                graph->layers.erase (graph->layers.begin () + std::ptrdiff_t(layer));
                layer     = 0;
                choice    = {};
                needs_fit = true;
                changed ();
            }

            ImGui::Spacing ();
        }

        ui::end_card ();

        // What inverse kinematics moves.

        if (ui::begin_card ("Body", Icon::person, Tint::green))
        {
            const std::vector< std::string > bones = bones_of (model.get ());

            const auto list = [&] (const char * label, std::vector< std::string > & chosen)
            {
                ImGui::PushID (label);
                ImGui::TextDisabled ("%s", label);

                int removed = -1;

                for (std::size_t i = 0; i < chosen.size (); ++i)
                {
                    ImGui::PushID (int(i));
                    ImGui::SetNextItemWidth (-ImGui::GetFrameHeight () - ImGui::GetStyle ().ItemSpacing.x);
                    if (choose ("##bone", chosen[i], bones)) changed ();
                    ImGui::SameLine ();
                    if (ui::icon_button ("remove", Icon::trash, Tint::red, "Take it out")) removed = int(i);
                    ImGui::PopID ();
                }

                if (removed >= 0) { chosen.erase (chosen.begin () + removed); changed (); }

                ImGui::SetNextItemWidth (-FLT_MIN);

                if (ImGui::BeginCombo ("##add", "Add a bone"))
                {
                    for (const std::string & bone : bones) if (ImGui::Selectable (bone.c_str ())) { chosen.push_back (bone); changed (); }
                    ImGui::EndCombo ();
                }

                ImGui::PopID ();
            };

            const auto one = [&] (const char * label, std::string & bone)
            {
                ui::property (label, 8.f);
                ImGui::SetNextItemWidth (-FLT_MIN);
                ImGui::PushID (label);
                if (choose ("##bone", bone, bones, "none")) changed ();
                ImGui::PopID ();
            };

            list ("Feet", graph->body.feet);
            list ("Look, from the body to the head", graph->body.look);
            one  ("Left hand",  graph->body.left_hand);
            one  ("Right hand", graph->body.right_hand);

            ImGui::Spacing ();
        }

        ui::end_card ();
    }

}
