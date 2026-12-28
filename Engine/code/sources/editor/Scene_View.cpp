// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "Scene_View.hpp"

#include "core/Log.hpp"
#include "editor/Project_Picture.hpp"

#include <glad/glad.h>

#include <fstream>
#include <vector>

#include "Inspector_View.hpp"

#include "Asset_Drag.hpp"
#include "Widgets.hpp"
#include "core/Window.hpp"
#include "editor/Editor.hpp"
#include "systems/Debug_UI_System.hpp"
#include "systems/Render_System.hpp"
#include "systems/Ui_System.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <string>

#include <glm/common.hpp>

namespace engine
{

    void Scene_View::draw (bool & open, float delta_time)
    {
        ImGui::PushStyleVar (ImGuiStyleVar_WindowPadding, { 0.f, 0.f });

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav;

        const bool visible = ui::begin_panel ("Scene", Icon::scene, Tint::yellow, &open, flags);

        ImGui::PopStyleVar ();

        if (!visible)
        {
            services.debug_ui .set_area      ({});
            services.ui_system.set_safe_area ({});
            ui::end_panel ();
            return;
        }

        const ImVec2 cursor = ImGui::GetCursorScreenPos ();
        const ImVec2 room   = ImGui::GetContentRegionAvail ();

        // Whole pixels, so that each one of the texture is one of the screen.
        const ImVec2 corner (std::floor (cursor.x), std::floor (cursor.y));
        const ImVec2 size   (std::floor (std::max (room.x, 16.f)), std::floor (std::max (room.y, 16.f)));
        const ImVec2 end    (corner.x + size.x, corner.y + size.y);

        // On a device the scene is drawn at its size, and shown as large as it fits, with bands around.

        const Device_Choice & choice = workspace.get_device ();
        const glm::ivec2      device = choice.size ();
        const bool            framed = device.x > 0;
        const Ui_Margins      safe   = choice.safe ();

        View_Area area { { corner.x, corner.y }, { size.x, size.y } };

        if (framed) area = fit_device (area.position, area.size, glm::vec2(device));

        services.ui_system.set_safe_area (safe);

        wanted_width  = framed ? device.x : int(size.x);
        wanted_height = framed ? device.y : int(size.y);

        ImDrawList & list = *ImGui::GetWindowDrawList ();

        const ImVec2 from (area.position.x, area.position.y);
        const ImVec2 to   (from.x + area.size.x, from.y + area.size.y);

        if (framed) list.AddRectFilled (corner, end, IM_COL32(12, 10, 20, 255));

        // The first row of an OpenGL texture is the one at the bottom.
        if (target.get_texture ()) list.AddImage (ImTextureRef(ImTextureID(target.get_texture ())), from, to, { 0.f, 1.f }, { 1.f, 0.f });

        if (safe.left + safe.top + safe.right + safe.bottom > 0.f)
        {
            list.AddRect ({ from.x + safe.left  / area.pixels, from.y + safe.top    / area.pixels },
                          { to.x   - safe.right / area.pixels, to.y   - safe.bottom / area.pixels }, ui::color (Tint::yellow, 0.8f), 0.f, ui::px (1.5f));
        }

        ImGui::SetNextItemAllowOverlap ();
        ImGui::InvisibleButton ("canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);

        // Alt turns the camera around with a drag: letting go of it does not go to the menus.
        ImGui::SetItemKeyOwner (ImGuiMod_Alt);

        area.hovered = ImGui::IsItemHovered () || ImGui::IsItemActive ();
        area.focused = ImGui::IsWindowFocused ();
        area.scale   = ImGui::GetWindowDpiScale ();             // of the screen where it is

        // With the buttons of the camera too, so that the keys that move it are for the scene.
        if (ImGui::IsItemHovered () && (ImGui::IsMouseClicked (ImGuiMouseButton_Right) || ImGui::IsMouseClicked (ImGuiMouseButton_Middle))) ImGui::SetWindowFocus ();

        services.debug_ui.set_area (area);

        // After Escape, a click on the picture gives the mouse back to the game.
        if (services.editor.is_playing () && ImGui::IsItemHovered () && ImGui::IsMouseClicked (ImGuiMouseButton_Left))
        {
            ImGui::SetWindowFocus ();
            services.editor.give_mouse ();
        }

        for (const Asset_Type type : { Asset_Type::model, Asset_Type::prefab, Asset_Type::material, Asset_Type::sound, Asset_Type::texture, Asset_Type::animation })
        {
            if (const auto asset = accept_asset (type)) services.editor.drop (*asset);
        }

        if (const auto asset = accept_asset (Asset_Type::scene)) workspace.open_scene (asset->path);

        // A script goes to the object it is dropped on, or to all the selected ones if that is one of them.
        if (const auto asset = accept_asset (Asset_Type::script))
        {
            const Entity under = services.editor.get_under_mouse ();

            if (services.registry.valid (under))
            {
                if (!std::ranges::count (services.debug_ui.get_selection (), under)) services.debug_ui.set_selected (under);

                add_script_file (services, asset->path, services.debug_ui.get_selection ());
            }
        }

        list.PushClipRect (corner, end, true);

        services.debug_ui.draw_overlays (area);
        services.editor  .draw_in_view  (area, delta_time);

        draw_options ();

        // While the game runs, the frame moves: changes made now are lost when it stops.

        const float line = std::max (ui::em () * 0.18f, ui::px (2.f));

        if (services.editor.is_playing ()) ui::draw_moving_border (list, { corner.x + line * 0.5f, corner.y + line * 0.5f }, { end.x - line * 0.5f, end.y - line * 0.5f }, line);
        else if (services.editor.get_mode () == Editor::Mode::paused) list.AddRect (corner, end, ui::color (Tint::yellow), 0.f, line);

        list.PopClipRect ();

        ui::end_panel ();
    }

    void Scene_View::draw_options ()
    {
        const ImVec2 corner = ImGui::GetWindowPos ();
        const ImVec2 inside = ImGui::GetWindowContentRegionMin ();
        const float  gap    = ui::em () * 0.7f, side = ImGui::GetFrameHeight ();

        ImGui::SetCursorScreenPos ({ corner.x + inside.x + gap, corner.y + inside.y + gap });

        const ImVec2 place = ImGui::GetCursorScreenPos ();
        ImGui::GetWindowDrawList ()->AddRectFilled (place, { place.x + side, place.y + side }, ui::color (ui::theme ().window, 0.85f), ImGui::GetStyle ().FrameRounding);

        if (ui::icon_button ("options", Icon::eye, Tint::yellow, "What is shown")) ImGui::OpenPopup ("options");

        ImGui::SameLine ();
        draw_devices ();

        ImGui::SetNextWindowSize ({ ui::em () * 17.f, 0.f });

        if (!ImGui::BeginPopup ("options")) return;

        ui::toggle ("Names",         services.editor.get_show_labels ());
        ui::toggle ("Interface",     services.editor.get_show_ui ());
        ui::toggle ("Colliders",     services.debug_ui.get_show_colliders ());

        if (services.debug_ui.get_show_colliders ())
        {
            // The colours of the boxes.
            ImGui::TextColored ({ 0.95f, 0.35f, 0.30f, 1.f }, "static");
            ImGui::SameLine (); ImGui::TextColored ({ 0.35f, 0.90f, 0.40f, 1.f }, "dynamic");
            ImGui::SameLine (); ImGui::TextColored ({ 1.00f, 0.85f, 0.20f, 1.f }, "trigger");
            ImGui::SameLine (); ImGui::TextColored ({ 0.35f, 0.65f, 1.00f, 1.f }, "rigid");
        }

        bool wireframe = services.render_system.is_wireframe ();
        if (ui::toggle ("Wireframe", wireframe)) services.render_system.set_wireframe (wireframe);

        ui::toggle ("Shadow areas", services.render_system.get_environment ().environment.show_cascades);

        bool vsync = services.window.is_vsync ();
        if (ui::toggle ("Vsync", vsync)) services.window.set_vsync (vsync);

        ImGui::Separator ();
        ui::drag ("Camera speed", services.editor.get_camera_speed (), 0.1f, 0.5f, 100.f, "%.1f");

        ImGui::EndPopup ();
    }

    void Scene_View::draw_devices ()
    {
        Device_Choice & choice = workspace.get_device ();

        bool changed = false;

        ImGui::SetNextItemWidth (ui::em () * 10.f);

        if (ImGui::BeginCombo ("##device", devices[choice.device].name, ImGuiComboFlags_HeightLarge))
        {
            for (int i = 0; i < int(std::size(devices)); ++i)
            {
                const Device &    device = devices[i];
                const std::string label  = device.width > 0 ? std::string(device.name) + "  " + std::to_string (device.width) + " x " + std::to_string (device.height) : device.name;

                if (ImGui::Selectable (label.c_str (), i == choice.device)) { choice.device = i; changed = true; }
            }
            ImGui::EndCombo ();
        }

        ImGui::SetItemTooltip ("Screen that the interface of the game is previewed on");

        if (choice.size ().x > 0)
        {
            ImGui::SameLine ();

            if (ui::icon_button ("turn", Icon::rotate, Tint::teal, "Turn the device", choice.turned)) { choice.turned = !choice.turned; changed = true; }
        }

        if (choice.is_own ())
        {
            ImGui::SameLine ();
            ImGui::SetNextItemWidth (ui::em () * 9.f);

            if (ImGui::InputInt2 ("##own", &choice.own.x, ImGuiInputTextFlags_EnterReturnsTrue)) changed = true;

            choice.own = glm::clamp (choice.own, glm::ivec2(64), glm::ivec2(4096));
        }

        if (changed) ImGui::MarkIniSettingsDirty ();
    }

    void Scene_View::draw_over_screen () const
    {
        if (!target.get_texture ()) return;

        const ImGuiViewport & screen = *ImGui::GetMainViewport ();

        ImGui::GetBackgroundDrawList ()->AddImage (ImTextureRef(ImTextureID(target.get_texture ())), screen.Pos, { screen.Pos.x + screen.Size.x, screen.Pos.y + screen.Size.y }, { 0.f, 1.f }, { 1.f, 0.f });
    }

    void Scene_View::save_picture (const std::filesystem::path & file) const
    {
        if (!target.get_texture ()) return;

        std::vector< std::uint8_t > rgba (std::size_t(target.get_width ()) * std::size_t(target.get_height ()) * 4);

        glBindFramebuffer (GL_READ_FRAMEBUFFER, target.get_buffer ());
        glReadPixels      (0, 0, target.get_width (), target.get_height (), GL_RGBA, GL_UNSIGNED_BYTE, rgba.data ());
        glBindFramebuffer (GL_READ_FRAMEBUFFER, 0);

        const std::vector< std::uint8_t > picture = make_picture (rgba, target.get_width (), target.get_height ());

        std::error_code error;
        std::filesystem::create_directories (file.parent_path (), error);

        std::ofstream output (file, std::ios::binary);
        output.write (reinterpret_cast< const char * >(picture.data ()), std::streamsize(picture.size ()));

        if (!output.flush ()) log_warning ("Editor: the picture of the project could not be written");
    }

    void Scene_View::apply_size ()
    {
        if (wanted_width == 0) return;                      // the window was not seen in this frame

        target.resize (wanted_width, wanted_height);
        services.render_system.set_output (Render_System::Output{ target.get_buffer (), target.get_width (), target.get_height () });

        wanted_width = 0;
    }

    void Scene_View::prepare ()
    {
        services.ui_system.set_safe_area ({});

        // Without the window of the scene the picture is the whole screen, not a device.
        if (!target.get_texture () || workspace.get_device ().size ().x > 0) target.resize (int(services.window.get_width ()), int(services.window.get_height ()));

        services.render_system.set_output (Render_System::Output{ target.get_buffer (), target.get_width (), target.get_height () });
    }

}
