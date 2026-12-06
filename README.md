# VibeCraft Launcher

**VibeCraft Launcher 1.0** and the **VibeCraft 1.0** game starter project.

- Language: C++20
- Graphics/window layer: GLFW + OpenGL
- Build system: CMake
- Target: Windows 10/11
- Planned mod format: `.vibe` (VibeScript)

## Project layout
- `Launcher/` — desktop launcher application
- `Game/` — VibeCraft game executable source
- `VibeScript/` — language/runtime design and example mods

## Build
Install CMake 3.24+ and Visual Studio 2022 (C++ workload recommended).

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

The first CMake configure downloads GLFW and requires an internet connection.

## Current status
This repository contains the initial C++ source foundation: a launcher that starts the game executable, a GLFW game window, the CMake build, and a sample `.vibe` mod syntax sketch.

It is **not yet a finished game or a tested Windows release**. Planned for version 1.0: voxel terrain, block placement/breaking, Survival and Creative modes, first/third-person camera, inventory, saving, and the VibeScript parser/runtime.
