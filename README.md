# Voxel Engine

A Minecraft-style voxel engine written from scratch in C++20 and OpenGL 3.3.

![Screenshot](docs/screenshot.png)

## Features

- **Procedural terrain**: OpenSimplex2 noise (via FastNoiseLite) generates a heightmap world.
- **Chunk streaming**: the world is 128 blocks tall, built from columns of 16×16×16 chunks. Columns load around the player as you move (12-column radius) and unload behind you, a couple per frame to avoid stutter.
- **Persistent edits**: blocks you break or place are kept when their chunk unloads, and restored when you come back (in memory for now; they're lost when you quit).
- **Efficient meshing**: only faces next to air are generated, including across chunk boundaries. Empty chunks are skipped entirely.
- **Ambient occlusion**: per-vertex AO, with quad flipping to avoid diagonal seams. Chunks wait for all 8 neighbouring columns before meshing, so AO is seamless across chunk edges and corners.
- **Block interaction**: DDA voxel raycasting to break and place blocks, with a wireframe highlight on the targeted block.
- **Extras**: gradient skybox, texture atlas, crosshair and 3-slot hotbar.

## Quick start

You need a C++20 compiler, CMake 3.20 or newer, and the **GLFW** and **GLM** libraries. GLAD, stb_image and FastNoiseLite are already included in `vendor/`.

### Linux (Ubuntu/Debian)

```bash
sudo apt install build-essential cmake libglfw3-dev libglm-dev

git clone https://github.com/lukedev45/voxel_engine.git
cd voxel_engine
cmake -S . -B build
cmake --build build -j

./build/VoxelEngine
```

On Fedora, install the dependencies with `sudo dnf install gcc-c++ cmake glfw-devel glm-devel`. On Arch, use `sudo pacman -S base-devel cmake glfw glm`.

### Windows (vcpkg)

```powershell
vcpkg install glfw3 glm

git clone https://github.com/lukedev45/voxel_engine.git
cd voxel_engine
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release

.\build\Release\VoxelEngine.exe
```

Builds are optimised (`Release`) by default; pass `-DCMAKE_BUILD_TYPE=Debug` for a debug build.

The build records where the `assets/` folder is, so you can start the program from any directory.

## Controls

| Input | Action |
| --- | --- |
| Mouse | Look around |
| `W` `A` `S` `D` | Move |
| Left click | Break block |
| Right click | Place block |
| `1` `2` `3` / scroll wheel | Select block: stone, dirt, grass |
| `Esc` | Quit |

The cursor is captured while the window is open. Press `Esc` to exit.

## Troubleshooting

- **`Could not find a package configuration file provided by "glfw3"` (or `"glm"`)**: the library isn't installed, or CMake can't see it. On Windows, check that you passed the vcpkg toolchain file.
- **`Failed to load texture`** or `Could not open shader file`: the repository was moved after it was built. Re-run the two `cmake` commands, or start the program from the repository root.
- **`Failed to create GLFW window`**: your GPU or driver doesn't support OpenGL 3.3 core. Update your graphics drivers.
- **macOS**: untested. The window setup requests the forward-compatible core context macOS requires, but it hasn't been tried on a Mac.

## Project structure

```
src/
  main.cpp           Game loop, input, HUD, sky and highlight rendering
  World.*            Chunk columns, streaming queue, saved edits, voxel access, raycasting
  Chunk.*            16³ chunk: terrain generation, face-culled meshing, ambient occlusion
  Camera.*           First-person camera
  Shader.*           Shader loading and uniforms
  Window.*           GLFW window and OpenGL context
  TextureLoader.*    Texture atlas loading (stb_image)
  BlockData.h        Block types and atlas tile mapping
  Assets.h           Locates the assets/ folder
assets/
  shaders/           GLSL shaders (blocks, sky, highlight, HUD)
  textures/atlas.png Block texture atlas
vendor/              GLAD, stb_image, FastNoiseLite
```
