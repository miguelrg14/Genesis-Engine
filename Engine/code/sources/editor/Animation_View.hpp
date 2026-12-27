// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "Animation_Preview.hpp"
#include "animation/Animation_Player.hpp"
#include "components.hpp"
#include "ecs/Entity.hpp"
#include "editor/Graph_Layout.hpp"
#include "editor/Preview_Choice.hpp"

#include <memory>
#include <string>
#include <vector>

#include <imgui.h>

namespace engine
{

    class Thumbnails;

    /// The window of an animation graph: its states and arrows on a canvas, its parameters, a card with
    /// what is chosen, a character that plays it and the events of its clips. While the game runs it shows
    /// where one of the characters that use it is.
    ///
    /// It is in four files: Animation_View.cpp has the frame, the bar and the values; Graph_Canvas.cpp the
    /// canvas; Animation_Cards.cpp the cards; Animation_Timeline.cpp the preview and the events.
    class Animation_View
    {
        using Graph = Animation_Graph;

        /// What is chosen. By name, so that it is still right after an undo.
        struct Choice
        {
            std::vector< std::string > states;
            std::string                from, to;            // of the arrow; from "" is any state
            bool                       arrow = false;
            std::string                event_clip;          // of the event
            float                      event_at = -1.f;
        };

        Editor_Services & services;
        Workspace       & workspace;
        Thumbnails      & thumbnails;

        std::shared_ptr< Graph > graph;                     // the one of the window
        std::string              shown;                     // its path

        std::vector< std::string > files;                   // of animations
        double                     files_until = 0.0;       // looked for again then

        Entity      watched  = null_entity;                 // whose state is shown while the game runs
        Entity      followed = null_entity;                 // the selected one when it was last looked at
        std::size_t layer    = 0;
        Choice      choice;

        // The canvas.

        Graph_View view;
        bool       needs_fit = true;
        bool       view_moved = false;                      // by hand: it is not fitted again by itself
        glm::vec2  fitted_size { 0.f };                     // of the canvas, when it was

        enum class Drag { none, pan, states, link, box };

        Drag                     drag = Drag::none;
        glm::vec2                grabbed { 0.f };           // where the drag began, in the graph
        std::vector< glm::vec2 > places;                    // of the chosen states then
        std::string              linked;                    // where the new arrow comes from
        std::vector< std::string > before_box;
        glm::vec2                any_place { 0.f };         // of the box of any state; not saved
        bool                     any_moved = false;
        glm::vec2                menu_point { 0.f };
        std::string              menu_state;                // of the right click; with any_menu, any state
        bool                     any_menu   = false;
        bool                     arrow_menu = false;

        std::string renamed;                                // the state whose name is being typed
        bool        rename_starts = false;
        char        typed [64] {};

        int drawn_frame = -10;
        bool focused    = false;

        // Preview.

        Animation_Preview                      preview;
        Animation_Player                       player;      // of the whole graph, with the values of the preview
        std::shared_ptr< const Graph_Binding > binding;
        std::shared_ptr< const Model >         bound_model;
        unsigned                               bound_version = 0;
        std::vector< Animation_Player::Told >  told;
        bool                                   playing     = true;
        bool                                   shows_bones = false;

        Preview_Choice                         watch;       // what the preview plays
        Preview_Choice                         solo_of;     // what `solo` was made for
        Animation_Player                       solo;        // of one state or one clip
        std::shared_ptr< Graph >               solo_graph;
        std::shared_ptr< const Graph_Binding > solo_binding;
        unsigned                               solo_version = 0, solo_stamp = 0;
        std::shared_ptr< const Model >         solo_model;

        std::string                            timeline_clip;
        bool                                   drags_event = false;
        std::string                            renamed_event;
        float                                  renamed_at    = -1.f;
        bool                                   timeline_open = false;   // in a low window
        int                                    tab = 0;                 // in a narrow one

    public:

        Animation_View (Editor_Services & given_services, Workspace & given_workspace, Thumbnails & given_thumbnails)
        :
            services  (given_services  ),
            workspace (given_workspace ),
            thumbnails(given_thumbnails)
        {
        }

        void draw (bool & open);

        /// Opens the window with the graph of that file.
        void show (const std::string & path);

        // For the actions of the editor.

        /// What the last frame said: the keys that delete and duplicate are for the graph.
        bool is_focused () const;
        bool has_chosen () const { return !choice.states.empty () || choice.arrow || choice.event_at >= 0.f; }

        void remove_chosen    ();
        void duplicate_chosen ();
        void choose_all       ();
        void see_chosen       ();
        void arrange_layer    ();

    private:

        // Animation_View.cpp

        void hold           (const std::string & path);
        void choose_graph   ();
        void forget_missing ();
        void changed        ();                             // the graph is another one: a step to undo
        bool is_running     () const;                       // the game, with a character to look at

        Animator *                     watched_animator () const;
        std::shared_ptr< const Model > find_model       () const;
        Graph::Layer *                 current_layer    () const;
        Graph::State *                 find_state       (const std::string & name) const;

        /// The preview plays it, from its start.
        void play_in_preview (const Preview_Choice & chosen);

        /// Who plays what the preview shows: the character of the game while it runs and the whole graph
        /// is chosen, or a player of the window.
        Animation_Player & shown_player ();
        bool               shows_game   () const;

        /// Where the layer of the window is in what is shown: in the game, or in the preview. Null if
        /// the preview plays a clip, or a state of another layer.
        const Animation_Player::Moment * shown_moment () const;

        float value_of  (const std::string & parameter) const;
        void  set_value (const std::string & parameter, float value);

        void draw_bar      (const std::vector< Graph_Problem > & problems);
        void draw_values   ();
        void draw_play_strip ();
        void draw_new_menu ();
        void select_problem (const Graph_Problem & problem);

        // Graph_Canvas.cpp

        void      draw_canvas    (const glm::vec2 & size, const std::vector< Graph_Problem > & problems);
        void      draw_menu      ();
        void      fit            (const glm::vec2 & size);
        glm::vec2 any_box_place  () const;
        void      add_state      (const glm::vec2 & place, const std::string & clip = {});
        void      link           (const std::string & from, const std::string & to);
        void      choose_state   (const std::string & name, bool adds);
        void      choose_arrow   (const std::string & from, const std::string & to);
        void      start_rename   (const std::string & name);

        // Animation_Cards.cpp

        void draw_details     ();
        void draw_state_card  (Graph::State & state);
        void draw_arrow_cards ();
        void draw_layer_cards ();

        // Animation_Timeline.cpp

        void update_preview (float delta_time);
        void draw_preview   (float height);
        void draw_timeline  (const glm::vec2 & size);
    };

}
