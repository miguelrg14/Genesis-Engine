// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include "scripting/Cs_Runtime.hpp"
#include "scripting/Script.hpp"

#include <string>
#include <vector>

namespace engine
{

    /// A script that is a file, "scripts/Door.cs", on one object. Its values are here while the game is
    /// stopped; once it runs, they are in its object of C#.
    class Cs_Script final : public Script
    {
        Cs_Runtime               & runtime;
        std::string                file;
        std::vector< Script_Slot > slots;
        Kept_Fields                kept;                // the values, while there is no class
        std::string                error;               // why it stopped while running
        unsigned                   generation = 0;      // of the scripts that the slots are from
        int                        handle     = 0;      // of its object of C#, or none
        int                        methods    = 0;      // a bit for each one that the class has
        bool                       started    = false;  // Start has run
        bool                       stopped    = false;
        float                    * spent      = nullptr; // of its file, in the frame

    public:

        Cs_Script (Cs_Runtime & runtime, std::string file);
       ~Cs_Script () override;

        void on_create      () override;
        void on_update      (float delta_time) override;
        void on_late_update (float delta_time) override;
        void on_destroy     () override;

        const std::string & get_file () const override { return file; }

        /// What the card says: the mistake of the file, or the error that stopped this object.
        std::string get_problem () override;

        void reflect (Archive & archive);

        /// Nothing if there is no field with that name.
        Script_Value get_value (const std::string & field);

        bool is_stopped () const { return stopped; }

    private:

        bool sync    ();                                // false if there is no class to run
        void create  ();
        void release ();
        void pull    ();                                // from the object to the slots
        void push    (const Script_Slot & slot);
        void call    (int method);
    };

}
