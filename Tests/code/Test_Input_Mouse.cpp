// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"
#include "Input_Tester.hpp"

using namespace engine;

TEST (the_game_has_the_mouse_only_when_it_asks)
{
    Input input;

    CHECK (!input.takes_mouse ());

    input.capture_mouse (true);
    CHECK (input.wants_mouse () && input.takes_mouse ());

    input.capture_mouse (false);
    CHECK (!input.takes_mouse ());
}

TEST (escape_frees_the_mouse_and_a_click_gives_it_back)
{
    Input input;
    input.capture_mouse (true);

    input.allow_mouse (false);                      // what the editor does on Escape
    CHECK (!input.takes_mouse () && input.wants_mouse ());

    input.allow_mouse (true);                       // and on a click on the scene
    CHECK (input.takes_mouse ());
}

TEST (a_menu_of_the_game_frees_the_mouse)
{
    Input input;
    input.capture_mouse (true);

    input.set_menu_open (true);
    CHECK (!input.takes_mouse ());

    Input_Tester::next_key (input, SDL_SCANCODE_UNKNOWN);      // a new frame without the menu
    CHECK (input.takes_mouse ());
}
