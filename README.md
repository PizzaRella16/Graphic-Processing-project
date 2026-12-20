# Picnic in Giant World 🧺

![Picnic in giant world](docs/images/cover.jpg)

A 3D OpenGL scene where you are as small as a mouse, walking around a giant picnic blanket full of food, candles and a gingerbread house.

**Student:** Istrate Oana Georgia Cristiana, group 30432/1
**Subject:** Graphic Processing, Technical University of Cluj-Napoca, 2026-2027
**Coordinating teacher:** Serban Nicolae Marinescu

**Built with:** C++, OpenGL 4.1 core, GLFW, GLEW, GLM, tinyobjloader, stb_image. The scene was put together in Blender (and some models were taken from Roblox Studio).

---

## The scene

The whole world is a picnic blanket. You can walk anywhere on it, climb on top of the food, and fly above it, but you cannot leave it.

![The scene from above](docs/images/scene_top.jpg)

- **The ground:** biscuits and a picnic cover, with collision at the edges.
- **The gingerbread house:** rotated 45°, with a door that opens so you can walk inside.
- **Inside the house:** a candy couch, a candy cane, a picture of the controls, and a gummy bear standing on a macaroon.
- **The coffee corner:** a moka pot that pours coffee into a mug.
- **The food:** pancakes, burger, melted ice cream, croissant, ham, cheese, fruit, bread, hot dog and a cake stand, all giant compared to you.
- **Decorations:** plates, fork, baskets, teapot, flowers, and 7 candles that light the scene at night.
- **The sky:** a pink day sky and a dark night sky, both slowly moving.

| The house | Inside the house |
|---|---|
| ![House](docs/images/house.jpg) | ![House interior](docs/images/house_interior.jpg) |

## Features

- **Intro cutscene:** the camera flies around the scene along a Catmull-Rom spline (skip with Enter).
- **Walking, flying and sitting**, with smooth height changes so you can climb on the food.
- **Collision detection** with axis-aligned bounding boxes (the house walls are tested in the house's rotated space, and you slide along walls instead of stopping).
- **Animations:** the door opening on its hinge, and the coffee pouring (a small state machine: tilt, pour, return).
- **Object transformations:** the gummy bear can be rotated, tilted and scaled around a pivot at its feet.
- **Lights (Phong):** sun or moon (directional), 7 candles (point lights with attenuation), and a flashlight (spotlight with a soft edge).
- **Shadows:** shadow mapping for the sun and moon with PCF, plus cube shadow maps for the candles.
- **Fog, rain and wind:** height-limited exponential squared fog, 3000 rain particles, and gusty wind that slants the rain.
- **Day and night** switching, **solid / wireframe** view, **smooth / flat** shading, and a **reset**.

| Pouring coffee | The gummy bear |
|---|---|
| ![Coffee](docs/images/coffee.jpg) | ![Gummy bear](docs/images/gummy_bear.jpg) |

| Night with candles | Flashlight |
|---|---|
| ![Night](docs/images/night_candles.jpg) | ![Flashlight](docs/images/flashlight.jpg) |

| Fog and rain | Wireframe |
|---|---|
| ![Fog and rain](docs/images/fog_rain.jpg) | ![Wireframe](docs/images/wireframe.jpg) |

## Project structure

| File | What it does |
|---|---|
| `main.cpp` | Initialization, render loop, input, animations, rain and wind, shader uniforms |
| `Camera.cpp` | Camera position and orientation, movement, flying, sitting, collisions |
| `Model3D.cpp` | Loads an .obj model with its materials and textures and draws it |
| `Mesh.cpp` | One part of a model with a single material (buffers and textures) |
| `Shader.cpp` | Loads, compiles and links shaders |
| `Window.cpp` | Creates the window and OpenGL context |
| `shaders/` | `basic` (lighting, shadows, fog), `sky`, `shadow`, `candleShadow`, `rain` |
| `models/` | `ground` (the static scene), `door`, `gummy_bear`, `moka_pot`, `coffee_stream`, `coffee_surface`, `sky_light`, `sky_night` |

## Controls

| Group | Key | Action |
|---|---|---|
| General | `Esc` | Exit |
| | `Enter` | Skip the intro |
| | `R` | Reset the scene |
| Movement | `W` `A` `S` `D` | Move forward / left / backward / right |
| | Left mouse button + drag | Look around |
| | `T` | Start / stop flying |
| | `Space` / `Left Shift` | Fly up / down (while flying) |
| | `C` | Sit down / stand up |
| Objects | `Q` / `E` | Rotate the gummy bear left / right |
| | `Z` / `X` | Tilt the gummy bear forward / backward |
| | `+` / `-` | Make the gummy bear bigger / smaller |
| | `O` | Open / close the door |
| | `P` | Pour the coffee |
| Environment | `3` | Day / night |
| | `4` | Fog on / off |
| | `5` | Rain on / off |
| | `6` | Wind on / off (visible while it rains) |
| | `F` | Flashlight on / off |
| View | `1` | Solid / wireframe |
| | `2` | Flat / smooth shading |

---

## How to run

### Requirements

- Windows with **Visual Studio 2022 or newer** and the "Desktop development with C++" workload (the project uses the C++20 standard).
- A graphics card that supports **OpenGL 4.1**.
- The OpenGL libraries from the lab: **GLFW**, **GLEW** (static, `glew32s.lib`) and **GLM**. tinyobjloader and stb_image are already included in the project.

### Steps

1. **Get the libraries.** Use the `OpenGL_dev_libs` folder from the Graphic Processing labs (it has an `include` and a `lib` folder).
2. **Open the project.** Double-click `GP_Project.slnx` (or open `GP_Project.vcxproj`) in Visual Studio.
3. **Point the project to the libraries** (only needed if your folder is somewhere else). In *Project → Properties*, for the **x64** platform:
   - *C/C++ → General → Additional Include Directories*: the path to `OpenGL_dev_libs\include`
   - *Linker → General → Additional Library Directories*: the path to `OpenGL_dev_libs\lib`
   - *Linker → Input → Additional Dependencies* should contain `glfw3.lib; glew32s.lib; opengl32.lib`
4. **Choose the configuration** `Debug` or `Release` and the platform **x64** in the toolbar.
5. **Build and run** with *Local Windows Debugger* (or `F5`).

The models and shaders are loaded with relative paths (`models/...`, `shaders/...`), so the program must start with the **project folder** (the one containing `models/` and `shaders/`) as its working directory. Visual Studio does this by default. If you run the `.exe` directly, copy the `models` and `shaders` folders next to it first.

The `ground` model is large (about 36 MB with many textures), so the first load can take a few seconds. After loading, the intro starts. Press `Enter` to skip it.
