// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Test_Framework.hpp"
#include "Input_Tester.hpp"

#include <components/Transform.hpp>
#include <components/Ui_Components.hpp>
#include <core/Input.hpp>
#include <editor/Devices.hpp>
#include <events/Event_Bus.hpp>
#include <events/Ui_Events.hpp>
#include <scene/Scene.hpp>
#include <scene/Type_Registry.hpp>
#include <systems/Ui_System.hpp>
#include <ui/Ui_Layout.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <vector>

using namespace engine;

namespace
{

    constexpr glm::vec2 full_hd { 1920.f, 1080.f };

    bool near_to (float a, float b)                         { return std::abs (a - b) < 0.01f; }
    bool equal_to (const glm::vec2 & a, const glm::vec2 & b) { return glm::length (a - b) < 0.01f; }

    Entity add_canvas (Registry & registry, const Ui_Canvas & canvas = {})
    {
        const Entity entity = registry.create ();
        registry.add< Transform >(entity);
        registry.add< Ui_Canvas >(entity, canvas);
        return entity;
    }

    Entity add_element (Registry & registry, Entity parent, const Ui_Element & element = {})
    {
        const Entity entity = registry.create ();
        registry.add< Transform  >(entity).parent = parent;
        registry.add< Ui_Element >(entity, element);
        return entity;
    }

    /// At the top left corner of the screen, so that its rectangles are easy to say.
    Entity add_box (Registry & registry, const glm::vec2 & size)
    {
        return add_element (registry, add_canvas (registry), { .anchor_min = { 0.f, 0.f }, .anchor_max = { 0.f, 0.f }, .pivot = { 0.f, 0.f }, .size = size });
    }

    Ui_Rect rect_of (const Ui_Screen & screen, Entity entity) { return screen.find (entity)->rect; }

    Ui_Rect place (Registry & registry, Entity entity) { return rect_of (lay_out_ui (registry, full_hd), entity); }

    /// A frame with scroll of 200 x 100, with a list of five buttons of 40 inside: 200 of content.
    struct Scrolled
    {
        Registry              registry;
        Entity                frame;
        Entity                list;
        std::vector< Entity > buttons;

        Scrolled ()
        {
            frame = add_box (registry, { 200.f, 100.f });
            registry.add< Ui_Scroll >(frame);

            list = add_element (registry, frame, { .anchor_min = { 0.f, 0.f }, .anchor_max = { 1.f, 0.f }, .pivot = { 0.5f, 0.f }, .size = { 0.f, 10.f } });
            registry.add< Ui_List >(list, Ui_List{ .spacing = 0.f, .padding = 0.f });

            for (int i = 0; i < 5; ++i)
            {
                buttons.push_back (add_element (registry, list, { .size = { 200.f, 40.f } }));
                registry.add< Ui_Button >(buttons.back ());
            }
        }

        float offset () { return registry.get< Ui_Scroll >(frame).offset.y; }
    };

}

TEST (an_old_list_is_placed_as_before)
{
    Registry registry;

    const Entity list = add_box (registry, { 300.f, 50.f });
    registry.add< Ui_List >(list, Ui_List{ .vertical = false, .stretch = false, .fit = false, .spacing = 10.f, .padding = 5.f });

    // More than there is room for: nothing shrinks.
    const Entity one = add_element (registry, list, { .size = { 200.f, 30.f } });
    const Entity two = add_element (registry, list, { .size = { 200.f, 30.f } });

    const Ui_Screen screen = lay_out_ui (registry, full_hd);

    CHECK (equal_to (rect_of (screen, list).size,     { 300.f, 50.f }));
    CHECK (equal_to (rect_of (screen, one).position,  { 5.f,   10.f }));
    CHECK (equal_to (rect_of (screen, two).position,  { 215.f, 10.f }));
    CHECK (equal_to (rect_of (screen, two).size,      { 200.f, 30.f }));
}

TEST (flexible_elements_share_the_free_room)
{
    Registry registry;

    const Entity list = add_box (registry, { 400.f, 50.f });
    registry.add< Ui_List >(list, Ui_List{ .vertical = false, .fit = false, .spacing = 0.f, .padding = 0.f });

    const Entity fixed = add_element (registry, list, { .size = { 100.f, 30.f } });
    const Entity one   = add_element (registry, list, { .size = { 50.f,  30.f } });
    const Entity three = add_element (registry, list, { .size = { 50.f,  30.f } });

    registry.add< Ui_Size >(one,   Ui_Size{ .flexible = { 1.f, 0.f } });
    registry.add< Ui_Size >(three, Ui_Size{ .flexible = { 3.f, 0.f } });

    const Ui_Screen screen = lay_out_ui (registry, full_hd);

    CHECK (near_to (rect_of (screen, fixed).size.x, 100.f));
    CHECK (near_to (rect_of (screen, one  ).size.x, 50.f + 50.f));
    CHECK (near_to (rect_of (screen, three).size.x, 50.f + 150.f));
    CHECK (near_to (rect_of (screen, three).end ().x, 400.f));
}

TEST (nothing_is_smaller_than_its_minimum)
{
    Registry registry;

    const Entity list = add_box (registry, { 200.f, 50.f });
    registry.add< Ui_List >(list, Ui_List{ .vertical = false, .fit = false, .spacing = 0.f, .padding = 0.f });

    const Entity one = add_element (registry, list, { .size = { 200.f, 30.f } });
    const Entity two = add_element (registry, list, { .size = { 100.f, 30.f } });

    registry.add< Ui_Size >(one, Ui_Size{ .minimum = { 100.f, 0.f } });
    registry.add< Ui_Size >(two, Ui_Size{ .minimum = { 50.f,  0.f } });

    // 100 too many, of 150 that they can give: in proportion.
    CHECK (near_to (place (registry, one).size.x, 200.f - 100.f * 100.f / 150.f));
    CHECK (near_to (place (registry, two).size.x, 100.f - 100.f *  50.f / 150.f));

    registry.get< Ui_Element >(list).size.x = 20.f;

    CHECK (near_to (place (registry, one).size.x, 100.f));
    CHECK (near_to (place (registry, two).size.x,  50.f));
}

TEST (a_list_aligns_what_is_left)
{
    Registry registry;

    const Entity list  = add_box (registry, { 100.f, 300.f });
    const Entity child = add_element (registry, list, { .size = { 100.f, 100.f } });
    registry.add< Ui_List >(list, Ui_List{ .fit = false, .padding = 0.f });

    CHECK (near_to (place (registry, child).position.y, 0.f));

    registry.get< Ui_List >(list).align = 0.5f;
    CHECK (near_to (place (registry, child).position.y, 100.f));

    registry.get< Ui_List >(list).align = 1.f;
    CHECK (near_to (place (registry, child).position.y, 200.f));
}

TEST (a_grid_fills_rows_and_grows)
{
    Registry registry;

    const Entity grid = add_box (registry, { 250.f, 10.f });
    registry.add< Ui_Grid >(grid, Ui_Grid{ .cell = { 100.f, 50.f }, .spacing = { 10.f, 20.f }, .padding = 5.f });

    std::vector< Entity > cells;
    for (int i = 0; i < 5; ++i) cells.push_back (add_element (registry, grid));

    const Ui_Screen screen = lay_out_ui (registry, full_hd);

    // Two fit in 250, so three rows.
    CHECK (near_to  (rect_of (screen, grid).size.y, 5.f + 50.f * 3.f + 20.f * 2.f + 5.f));
    CHECK (equal_to (rect_of (screen, cells[0]).position, { 5.f,   5.f   }));
    CHECK (equal_to (rect_of (screen, cells[1]).position, { 115.f, 5.f   }));
    CHECK (equal_to (rect_of (screen, cells[4]).position, { 5.f,   145.f }));
    CHECK (equal_to (rect_of (screen, cells[4]).size,     { 100.f, 50.f  }));
}

TEST (a_grid_with_columns_keeps_them)
{
    Registry registry;

    const Entity grid = add_box (registry, { 100.f, 77.f });
    registry.add< Ui_Grid >(grid, Ui_Grid{ .cell = { 100.f, 50.f }, .spacing = { 0.f, 0.f }, .padding = 0.f, .columns = 3, .fit = false });

    std::vector< Entity > cells;
    for (int i = 0; i < 4; ++i) cells.push_back (add_element (registry, grid));

    const Ui_Screen screen = lay_out_ui (registry, full_hd);

    CHECK (near_to  (rect_of (screen, grid).size.y, 77.f));
    CHECK (equal_to (rect_of (screen, cells[2]).position, { 200.f, 0.f  }));
    CHECK (equal_to (rect_of (screen, cells[3]).position, { 0.f,   50.f }));
}

TEST (an_element_fits_its_text)
{
    Registry registry;

    const Entity label = add_box (registry, { 100.f, 10.f });
    registry.add< Ui_Text >(label);
    registry.add< Ui_Fit  >(label, Ui_Fit{ .width = false, .height = true });

    // Twice as wide as the element: a wrapped text takes two lines of 20.
    const Ui_Measure_Text measure = [] (const Ui_Text & , float width) { return width > 0.f ? glm::vec2(width, 40.f) : glm::vec2(200.f, 20.f); };

    const auto size_of = [&] { return rect_of (lay_out_ui (registry, full_hd, nullptr, null_entity, {}, measure), label).size; };

    CHECK (equal_to (size_of (), { 100.f, 20.f }));

    registry.get< Ui_Text >(label).wrap = true;
    CHECK (equal_to (size_of (), { 100.f, 40.f }));

    registry.get< Ui_Fit >(label).width = true;
    CHECK (equal_to (size_of (), { 200.f, 40.f }));

    // Without a font the size of the element stays.
    CHECK (equal_to (place (registry, label).size, { 100.f, 10.f }));

    // And with children, the largest of them.
    registry.remove< Ui_Text >(label);
    add_element (registry, label, { .size = { 70.f, 90.f } });
    add_element (registry, label, { .size = { 30.f, 20.f } });

    CHECK (equal_to (place (registry, label).size, { 70.f, 90.f }));
}

TEST (a_scroll_clips_and_is_not_clicked_outside)
{
    Scrolled scrolled;

    const Ui_Screen screen = lay_out_ui (scrolled.registry, full_hd);
    const Ui_Item * last   = screen.find (scrolled.buttons[4]);

    CHECK (near_to (last->rect.position.y, 160.f));
    CHECK (near_to (last->clip.end ().y,   100.f));
    CHECK (near_to (screen.find (scrolled.frame)->scroll_max.y, 100.f));
    CHECK (!last->is_under ({ 10.f, 170.f }));

    Event_Bus events;
    Input     input;
    Ui_System system (scrolled.registry, input, events);

    int clicks = 0;
    events.subscribe< Ui_Clicked >([&] (const Ui_Clicked & ) { ++clicks; });

    const auto click = [&] (const glm::ivec2 & mouse)
    {
        for (const bool down : { true, false })
        {
            system.lay_out     (full_hd);
            Input_Tester::next (input, mouse, down);
            system.execute     (0.016f);
            events.dispatch    ();
        }
    };

    click ({ 10, 170 });
    CHECK (clicks == 0 && !input.is_mouse_on_ui ());

    click ({ 10, 20 });
    CHECK (clicks == 1);

    // Dragging moves the list, and it is not a click.
    system.lay_out (full_hd);
    Input_Tester::next (input, { 10, 90 }, true);  system.execute (0.016f);
    system.lay_out (full_hd);
    Input_Tester::next (input, { 10, 40 }, true);  system.execute (0.016f);
    system.lay_out (full_hd);
    Input_Tester::next (input, { 10, 40 }, false); system.execute (0.016f);
    events.dispatch ();

    CHECK (near_to (scrolled.offset (), 50.f));
    CHECK (clicks == 1);
}

TEST (the_wheel_stops_at_the_end_of_the_list)
{
    Scrolled  scrolled;
    Event_Bus events;
    Input     input;
    Ui_System system (scrolled.registry, input, events);

    const auto turn = [&] (float steps)
    {
        system.lay_out     (full_hd);
        Input_Tester::next (input, { 10, 20 }, false);
        Input_Tester::wheel (input, steps);
        system.execute     (0.016f);
    };

    turn (-1.f);
    CHECK (near_to (scrolled.offset (), 60.f));
    CHECK (input.get_mouse_wheel () == 0.f);             // nothing else turns with it

    turn (-5.f);
    CHECK (near_to (scrolled.offset (), 100.f));

    turn (9.f);
    CHECK (near_to (scrolled.offset (), 0.f));

    // Something on top of the list, and not inside it: the list does not move.
    const Entity cover = add_box (scrolled.registry, { 200.f, 100.f });
    scrolled.registry.add< Ui_Image >(cover);
    scrolled.registry.get< Ui_Canvas >(scrolled.registry.get< Transform >(cover).parent).order = 1;

    turn (-1.f);
    CHECK (near_to (scrolled.offset (), 0.f));
    destroy_branch (scrolled.registry, cover);

    // An offset that is too far is shown at the end.
    scrolled.registry.get< Ui_Scroll >(scrolled.frame).offset.y = 5000.f;
    CHECK (near_to (place (scrolled.registry, scrolled.buttons[4]).end ().y, 100.f));
}

TEST (focus_scrolls_into_view)
{
    Scrolled  scrolled;
    Event_Bus events;
    Input     input;
    Ui_System system (scrolled.registry, input, events);

    scrolled.registry.view< Ui_Canvas >().each ([] (Entity , Ui_Canvas & canvas) { canvas.menu = true; });

    const auto frame = [&] (Key key = SDL_SCANCODE_UNKNOWN)
    {
        system.lay_out         (full_hd);
        Input_Tester::next_key (input, key);
        system.execute         (0.3f);
    };

    frame (); frame (); frame ();

    for (int i = 0; i < 4; ++i) { frame (SDL_SCANCODE_DOWN); frame (); }

    CHECK (scrolled.registry.get< Ui_Button >(scrolled.buttons[4]).focused);
    CHECK (std::abs (scrolled.offset () - 100.f) < 2.f);        // the button grows a little

    for (int i = 0; i < 4; ++i) { frame (SDL_SCANCODE_UP); frame (); }

    CHECK (scrolled.offset () < 2.f);
}

TEST (a_canvas_can_follow_the_width)
{
    Ui_Canvas canvas;
    const glm::vec2 wide { 3840.f, 1080.f };

    CHECK (near_to (canvas_scale (canvas, wide), 1.f));

    canvas.scaling = Ui_Scaling::width;  CHECK (near_to (canvas_scale (canvas, wide), 2.f));
    canvas.scaling = Ui_Scaling::height; CHECK (near_to (canvas_scale (canvas, wide), 1.f));
    canvas.scaling = Ui_Scaling::mix;    CHECK (near_to (canvas_scale (canvas, wide), std::sqrt (2.f)));
    canvas.scaling = Ui_Scaling::pixels; CHECK (near_to (canvas_scale (canvas, wide), 1.f));

    Registry     registry;
    const Entity element = add_element (registry, add_canvas (registry, { .scaling = Ui_Scaling::width }), { .size = { 100.f, 100.f } });

    CHECK (near_to (rect_of (lay_out_ui (registry, wide), element).size.x, 200.f));
}

TEST (the_safe_area_moves_the_anchors)
{
    Registry registry;

    const Ui_Element corner { .anchor_min = { 0.f, 0.f }, .anchor_max = { 0.f, 0.f }, .pivot = { 0.f, 0.f }, .size = { 10.f, 10.f } };

    const Entity canvas = add_canvas  (registry, { .scaling = Ui_Scaling::pixels });
    const Entity one    = add_element (registry, canvas, corner);

    const Ui_Margins notch { 20.f, 140.f, 0.f, 100.f };
    const auto       at = [&] { return rect_of (lay_out_ui (registry, full_hd, nullptr, null_entity, notch), one).position; };

    CHECK (equal_to (at (), { 0.f, 0.f }));

    registry.get< Ui_Canvas >(canvas).safe_area = true;
    CHECK (equal_to (at (), { 20.f, 140.f }));

    // A device on its side: what was at the top is at the left.
    Device_Choice choice;
    choice.choose ("Phone with notch");

    CHECK (choice.size () == glm::ivec2(1170, 2532) && choice.safe ().top == 141.f);

    choice.turned = true;
    CHECK (choice.size () == glm::ivec2(2532, 1170) && choice.safe ().left == 141.f && choice.safe ().right == 102.f && choice.safe ().top == 0.f);
}

TEST (the_mouse_is_right_on_a_scaled_device)
{
    // A screen of 1920 x 1080 in a panel of 1000 x 1000: half as large and more, with bands above and below.
    const View_Area area = fit_device ({ 100.f, 50.f }, { 960.f, 1000.f }, full_hd);

    CHECK (equal_to (area.size,     { 960.f, 540.f }));
    CHECK (equal_to (area.position, { 100.f, 280.f }));
    CHECK (near_to  (area.pixels, 2.f));
    CHECK (equal_to (area.to_view ({ 1920.f, 1080.f }), area.position + area.size));
    CHECK (equal_to (area.from_view (area.to_view ({ 300.f, 40.f })), { 300.f, 40.f }));

    Registry  registry;
    Event_Bus events;
    Input     input;
    Ui_System system (registry, input, events);
    system.set_area ([&] { return Ui_Rect{ area.position, area.size }; });

    const Entity button = add_box (registry, { 200.f, 100.f });
    registry.add< Ui_Button >(button);

    int clicks = 0;
    events.subscribe< Ui_Clicked >([&] (const Ui_Clicked & ) { ++clicks; });

    const auto click = [&] (const glm::ivec2 & mouse)
    {
        for (const bool down : { true, false })
        {
            system.lay_out     (full_hd);
            Input_Tester::next (input, mouse, down);
            system.execute     (0.016f);
            events.dispatch    ();
        }
    };

    click ({ 100 + 90, 280 + 40 });             // (180, 80) of the device
    CHECK (clicks == 1);

    click ({ 100 + 190, 280 + 40 });            // (380, 80): beyond it
    CHECK (clicks == 1);
}

TEST (new_fields_of_the_interface_are_saved)
{
    Registry      registry;
    Event_Bus     events;
    Type_Registry types;
    register_engine_types (types);

    Scene scene (registry, events, types, nullptr);

    const Entity canvas  = add_canvas  (registry, { .scaling = Ui_Scaling::mix, .match = 0.25f, .safe_area = true });
    const Entity element = add_element (registry, canvas);

    registry.add< Ui_List   >(element).align = 0.5f;
    registry.add< Ui_Size   >(element, Ui_Size{ .minimum = { 1.f, 2.f }, .flexible = { 3.f, 4.f } });
    registry.add< Ui_Fit    >(element, Ui_Fit{ .width = true, .height = false });
    registry.add< Ui_Grid   >(element).columns = 3;
    registry.add< Ui_Scroll >(element);

    scene.set_property (element, "Ui_Scroll.offset", "5 7");           // what scripts and the console use

    CHECK (equal_to (registry.get< Ui_Scroll >(element).offset, { 5.f, 7.f }));

    const std::string text = scene.to_text ();
    scene.from_text (text);

    CHECK (scene.to_text () == text);

    int found = 0;

    registry.view< Ui_Grid, Ui_Scroll, Ui_Size, Ui_Fit, Ui_List >().each ([&] (Entity entity, const Ui_Grid & grid, const Ui_Scroll & scroll, const Ui_Size & size, const Ui_Fit & fit, const Ui_List & list)
    {
        ++found;

        const Ui_Canvas & read = registry.get< Ui_Canvas >(registry.get< Transform >(entity).parent);

        CHECK (grid.columns == 3 && equal_to (scroll.offset, { 5.f, 7.f }) && equal_to (size.flexible, { 3.f, 4.f }));
        CHECK (fit.width && !fit.height && list.align == 0.5f);
        CHECK (read.scaling == Ui_Scaling::mix && read.match == 0.25f && read.safe_area);
    });

    CHECK (found == 1);
}

TEST (a_canvas_without_the_new_fields_loads_as_before)
{
    Registry      registry;
    Event_Bus     events;
    Type_Registry types;
    register_engine_types (types);

    Scene scene (registry, events, types, nullptr);

    scene.from_text (R"({ "entities": [ { "id": 0, "components": {
        "Ui_Canvas": { "reference": [800.0, 600.0], "order": 1, "visible": true, "menu": false },
        "Ui_List":   { "vertical": true, "stretch": true, "fit": true, "spacing": 4.0, "padding": 2.0 } } } ] })");

    int found = 0;

    registry.view< Ui_Canvas, Ui_List >().each ([&] (Entity , const Ui_Canvas & canvas, const Ui_List & list)
    {
        ++found;
        CHECK (canvas.scaling == Ui_Scaling::fit && canvas.match == 0.5f && !canvas.safe_area && canvas.order == 1);
        CHECK (list.align == 0.f && list.spacing == 4.f);
    });

    CHECK (found == 1);
}
