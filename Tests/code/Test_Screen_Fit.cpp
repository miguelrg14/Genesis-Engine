// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"

#include <editor/Screen_Fit.hpp>

#include <array>
#include <string>

using namespace engine;

namespace
{

    constexpr float title = 23.f;

    // A screen with a task bar, and one at its right.
    const std::array< Ui_Rect, 2 > screens { Ui_Rect{ { 0.f, 0.f }, { 1920.f, 1040.f } }, Ui_Rect{ { 1920.f, 0.f }, { 1920.f, 1040.f } } };
    const std::array< Ui_Rect, 1 > only    { screens[0] };

    bool is (const Ui_Rect & rect, float x, float y, float width, float height)
    {
        return rect.position.x == x && rect.position.y == y && rect.size.x == width && rect.size.y == height;
    }

}

TEST (a_window_of_a_missing_screen_comes_back_to_the_first)
{
    CHECK (is (fit_in_screens ({ { 2500.f, 100.f }, { 800.f, 600.f } }, only, title), 1120.f, 100.f, 800.f, 600.f));
}

TEST (a_window_that_is_seen_is_not_moved)
{
    CHECK (is (fit_in_screens ({ { 2500.f, 100.f }, {  800.f, 600.f } }, screens, title), 2500.f, 100.f,  800.f, 600.f));
    CHECK (is (fit_in_screens ({ { 1600.f,  50.f }, {  800.f, 600.f } }, screens, title), 1600.f,  50.f,  800.f, 600.f));     // on both
    CHECK (is (fit_in_screens ({ { 1900.f, 900.f }, { 1000.f, 600.f } }, only,    title),  920.f, 440.f, 1000.f, 600.f));     // only a corner of it is
}

TEST (a_window_bigger_than_the_screen_is_reduced)
{
    CHECK (is (fit_in_screens ({ { 1920.f, 23.f }, { 2500.f, 1400.f } }, only, title), 0.f, 23.f, 1920.f, 1017.f));
}

TEST (the_title_of_a_window_is_never_out_of_the_screen)
{
    CHECK (is (fit_in_screens ({ { 100.f,    0.f }, { 800.f, 600.f } }, screens, title),  100.f,   23.f, 800.f, 600.f));
    CHECK (is (fit_in_screens ({ { 2000.f, -50.f }, { 800.f, 600.f } }, screens, title), 2000.f,   23.f, 800.f, 600.f));      // stays in its screen
    CHECK (is (fit_in_screens ({ { 100.f, 1070.f }, { 800.f, 600.f } }, screens, title),  100.f,  440.f, 800.f, 600.f));      // under the task bar
}

TEST (screens_at_the_left_have_negative_places)
{
    const std::array< Ui_Rect, 2 > left { screens[0], Ui_Rect{ { -1920.f, 0.f }, { 1920.f, 1040.f } } };

    CHECK (is (fit_in_screens ({ { -1500.f,  100.f }, { 800.f, 600.f } }, left, title), -1500.f, 100.f, 800.f, 600.f));
    CHECK (is (fit_in_screens ({ { -1500.f, -200.f }, { 800.f, 600.f } }, left, title), -1500.f,  23.f, 800.f, 600.f));
    CHECK (is (fit_in_screens ({ { -3000.f,  100.f }, { 800.f, 600.f } }, only, title),     0.f, 100.f, 800.f, 600.f));
}

TEST (a_layout_of_a_missing_screen_is_brought_back)
{
    // A floating place with two panels, a window alone, and one inside the main window.
    const std::string text =
        "[Window][###Assets]\r\nViewportPos=2000,100\r\nViewportId=0x1\r\nPos=0,20\r\nSize=800,580\r\nDockId=0x00000009,0\r\n\r\n"
        "[Window][###World]\r\nViewportPos=2100,200\r\nViewportId=0x2\r\nPos=0,0\r\nSize=3000,600\r\n\r\n"
        "[Window][###Scene]\r\nPos=10,20\r\nSize=300,200\r\n\r\n"
        "[Docking][Data]\r\nDockNode  ID=0x00000009 Pos=2000,100 Size=800,600 Selected=0x1\r\n";

    const std::string fitted = fit_layout_in_screens (text, only, title);

    CHECK (fitted.find ("Pos=1120,100 Size=800,600")                              != std::string::npos);
    CHECK (fitted.find ("ViewportPos=1120,100\r\nViewportId=0x1\r\nPos=0,20\r\nSize=800,580") != std::string::npos);
    CHECK (fitted.find ("ViewportPos=0,200\r\nViewportId=0x2\r\nPos=0,0\r\nSize=1920,600")    != std::string::npos);
    CHECK (fitted.find ("[Window][###Scene]\r\nPos=10,20\r\nSize=300,200")        != std::string::npos);

    CHECK (fit_layout_in_screens (text, screens, title).find ("DockNode  ID=0x00000009 Pos=2000,100 Size=800,600") != std::string::npos);
    CHECK (fit_layout_in_screens (fitted, only, title) == fitted);
}
