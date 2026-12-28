# Roadmap

What is missing to make whole games and interactive applications with Genesis Engine, in the order in which I plan to do it. Each phase leaves the engine working, with its tests and its documentation.

The order follows two rules: first what a finished game cannot do without, and nothing that depends on a later phase.

## First: from a demo to any game

| Phase | Goal | Why here |
|---|---|---|
| 19 · Projects and export ✅ | A project is a folder with its settings, scenes and assets. The editor creates and opens projects, and *Build game* writes a folder with the game, which starts without the editor. Input as named actions (`jump`, `move`) whose keys are data and not code. | Without it the engine only makes its own demo. |
| 20 · Game interface ✅ | Text, images, buttons and bars as components, with anchors for any screen size, edited in the scene window and usable with a gamepad. | The HUD of the demo was written in Dear ImGui, which is for tools. |
| 21 · Editor for large scenes ✅ | Several objects selected at once, prefabs whose copies keep their differences, folders, renaming and moving assets without breaking what uses them. | Later phases add content; it has to be manageable before. |
| 22 · Physics and characters ✅ | Spheres, capsules and meshes as colliders, joints, layers, a character that climbs steps and slopes, queries by shape. | |
| 23 · Interface of the editor ✅ | A look of its own in every window: themes and layouts that the user makes and shares, keys that can be changed, a palette to find any command or object, visual editors (curves, gradients, materials with a large preview), movement that helps, first steps for who opens it for the first time, and the same care for contrast, text size and high resolution screens. | It is what is used all day, and the windows of the next phases are made with it. |
| 24 · Scripting language ✅ | Scripts in Lua, reloaded while the game runs, with the same events and fields in the inspector as the C++ ones. | Needs the input, interface and physics that it exposes. |
| 25 · Animation ✅ | State machine with blending, layers by body part, events in the clips, a window to edit it, inverse kinematics for feet, hands and head, and fewer poses for who is far. | |
| 26 · Two monitors and every screen ✅ | The windows of the editor work on a second monitor and come back where they were left, and the interface of the games gets vertical, horizontal and grid layouts, lists with scroll, elements that fit their content, and a choice of devices and resolutions to see it on each screen. | It is used all day and depends on nothing else. |
| 27 · Launcher ✅ | A program apart that opens before the editor: the projects, new ones from templates, and the versions of the releases on GitHub, to choose which one opens each project without building anything. | To use the engine nobody should need Visual Studio; most of the work of packaging is in CI already. |
| 28 · C# and debugging | Scripts in C# that are debugged with Visual Studio: breakpoints, stepping and variables. Lua and C++ stay. | It is what is missing most to program a game. |
| 29 · Physics and characters II | Ragdolls, vehicles and cloth. | Ragdolls go back and forth with the animation, which has its inverse kinematics since phase 25. |
| 30 · Transparency and effects | Transparency, decals, trails and richer particles, graphs to make shaders and effects, hair and water. | Transparency opens all the others. |
| 31 · Baked light | Light computed beforehand and kept with the scene, and probes for what moves and for reflections. | Worth doing once the materials, transparency too, are settled. |
| 32 · Navigation and behaviour | Navigation mesh made from the scene, paths, avoidance and behaviour trees. | It stands on its own, and comes earlier if a game needs enemies. |
| 33 · Other platforms | *Build game* asks for which platform: Windows and Linux first, then web and Android, each with its settings and the tools that it needs checked beforehand. | Needs CMake and the engine without anything that only exists in Windows, and shows what the graphics layer has to allow. |

## Then: graphics that do not depend on one API

| Phase | Goal | Why here |
|---|---|---|
| 34 · Graphics layer | The renderer talks to an interface of devices, buffers, pipelines and command lists. OpenGL becomes its first implementation, with the same image as before, checked by comparing captures. A frame graph decides the order of the passes. | Vulkan and DirectX 12 need it. Without it there would be three renderers. |
| 35 · Vulkan | Second implementation: explicit memory and synchronisation, commands recorded in several threads. | It is the closest to the new interface, and also works on Linux. |
| 36 · DirectX 12 | Third implementation, with shaders compiled from the same source as the others. | By then the interface is already proven with two. |
| 37 · Ray tracing | Acceleration structures for the scene, and shadows, reflections and ambient occlusion with the hardware of the card (DXR and `VK_KHR_ray_tracing_pipeline`). The current techniques stay for the cards that do not have it. | Only exists in the two previous APIs. |
| 38 · Path tracing | A mode that follows the light until the image converges, as a reference and for renders, and a real-time one with few rays per pixel, reuse of samples and a denoiser. | Uses the structures and materials of phase 37, and the baker of phase 31 to compare with. |

## In parallel, when a phase needs it

- **Rendering:** temporal antialiasing, levels of detail, terrain and vegetation.
- **Assets:** a cooked format with compressed textures and fast loading, streaming of large levels.
- **Sound:** buses and effects, long music read from disk.
- **Platforms:** CMake and a build on Linux, which phase 33 needs.
- **Networking:** replicated components with a server that has authority, and prediction in the client.
- **Quality:** captures compared in CI, reports of crashes, and a second demo of another kind to prove that the engine is not made for the first one.
