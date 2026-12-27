// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "systems/Animation_System.hpp"

#include "../animation/Graph_Binding.hpp"
#include "components/Animator.hpp"
#include "core/Log.hpp"
#include "core/Profiler.hpp"
#include "events/Animation_Events.hpp"
#include "events/Event_Bus.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

    namespace
    {

        /// Clips repeat: takes the time back to the start when it passes the end.
        float wrap (float time, const Animation_Clip & clip)
        {
            return clip.duration > 0.f ? time - std::floor (time / clip.duration) * clip.duration : 0.f;
        }

        bool follows_graph (const Animator & animator)
        {
            return animator.graph && !animator.graph->layers.empty () && animator.model && !animator.model->skeleton.joints.empty ();
        }

        bool is_bound (const Graph_Binding * binding, const Animator & animator)
        {
            return binding && binding->graph == animator.graph && binding->model == animator.model && binding->version == animator.graph->version;
        }

    }

    Animation_System::Animation_System (Registry & given_registry, Event_Bus & given_events)
    :
        System ("Animation_System", Priority::animation, given_registry),
        events (given_events)
    {
        set_simulation (true);
        writes< Animator >();
    }

    void Animation_System::bind (Animator & animator)
    {
        if (!follows_graph (animator)) { animator.binding.reset (); return; }

        if (is_bound (animator.binding.get (), animator)) return;

        for (const auto & binding : bindings) if (is_bound (binding.get (), animator)) { animator.binding = binding; return; }

        animator.binding = bind_graph (animator.graph, animator.model);
        bindings.push_back (animator.binding);

        for (const Graph_Problem & problem : find_problems (*animator.graph, animator.model.get ()))
        {
            log_warning ("Animation of %s: %s", animator.graph->model.c_str (), problem.text.c_str ());
        }
    }

    void Animation_System::execute (float delta_time)
    {
        registry.view< Animator >().each ([this] (Animator & animator) { bind (animator); });

        // What no character uses any more.
        std::erase_if (bindings, [] (const auto & binding) { return binding.use_count () == 1; });

        const Profile_Scope scope ("Poses");

        ++frame;

        parallel_each< Animator >(4, [this, delta_time] (Entity entity, Animator & animator)
        {
            const int period = skipping ? pose_period (animator.screen_size) : 1;

            // Spread by the entity, so they are not all posed in the same frame. Without bones yet, always.
            const bool poses = animator.bones.empty () || (period > 0 && (frame + unsigned(entity)) % unsigned(period) == 0);

            update (animator, delta_time, poses);
        });
    }

    void Animation_System::complete ()
    {
        // Here and not in the workers: Event_Bus is not safe between threads.
        registry.view< Animator >().each ([this] (Entity entity, Animator & animator)
        {
            for (const Animation_Player::Told & told : animator.told) events.publish (Animation_Event{ entity, told.name, told.state });

            animator.told.clear ();
        });
    }

    int Animation_System::pose_period (float screen_size)
    {
        if (screen_size >= 0.12f) return 1;
        if (screen_size >= 0.04f) return 2;

        return screen_size > 0.f ? 4 : 0;
    }

    void Animation_System::update (Animator & animator, float delta_time, bool poses)
    {
        if (!animator.model || animator.model->skeleton.joints.empty ()) return;

        if (follows_graph (animator) && is_bound (animator.binding.get (), animator))
        {
            // The machine and its events go on whether it is seen or not.
            animator.player.advance (*animator.binding, delta_time * animator.speed, animator.told);

            if (!poses) return;

            animator.player.make_pose (*animator.binding, animator.pose);
            compute_bones             (animator.model->skeleton, animator.pose, animator.bones);
            animator.has_new_pose = true;
            return;
        }

        const Animation_Clip * wanted = animator.model->find_clip (animator.clip);

        if (wanted != animator.playing)
        {
            animator.previous      = animator.playing;
            animator.previous_time = animator.time;
            animator.playing       = wanted;
            animator.time          = 0.f;
            animator.fade          = animator.previous && animator.fade_seconds > 0.f ? 0.f : 1.f;
        }

        const float step = delta_time * animator.speed;

        if (animator.playing) animator.time = wrap (animator.time + step, *animator.playing);

        const bool fading = animator.fade < 1.f && animator.previous;

        if (fading)
        {
            animator.fade          = std::min (animator.fade + delta_time / animator.fade_seconds, 1.f);
            animator.previous_time = wrap (animator.previous_time + step, *animator.previous);
        }

        if (!poses) return;

        Pose pose = animator.model->skeleton.rest;

        if (animator.playing) sample (*animator.playing, animator.time, pose);

        if (fading)
        {
            Pose old = animator.model->skeleton.rest;
            sample (*animator.previous, animator.previous_time, old);
            blend  (pose, old, 1.f - animator.fade);
        }

        compute_bones (animator.model->skeleton, pose, animator.bones);
    }

}
