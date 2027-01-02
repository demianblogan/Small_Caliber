<div align="center">

# SMALL CALIBER

**A top-down 3D tank action game inspired by Tank-O-Box,<br>
built from scratch with modern C++ and Direct3D 12.**

[![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/23)
[![Direct3D 12](https://img.shields.io/badge/Direct3D-12-107C10)](https://learn.microsoft.com/windows/win32/direct3d12/direct3d-12-graphics)
[![SDL3](https://img.shields.io/badge/SDL-3-1D4E89)](https://www.libsdl.org/)
![Windows x64](https://img.shields.io/badge/platform-Windows%20x64-0078D6)
<br>
[![CI](https://img.shields.io/github/actions/workflow/status/demianblogan/Small_Caliber/CI.yml?branch=main&label=CI&logo=githubactions&logoColor=white)](https://github.com/demianblogan/Small_Caliber/actions/workflows/CI.yml)
[![Status](https://img.shields.io/badge/status-in_development-orange)](Documentation/ROADMAP.md)
[![Milestone](https://img.shields.io/badge/milestone-0.5_First_Battle-1f6feb)](Documentation/ROADMAP.md)
[![License](https://img.shields.io/badge/license-PolyForm_Noncommercial_1.0-1f6feb)](LICENSE.md)

[About](#-about) •
[Screenshots](#-screenshots) •
[Planned Features](#-planned-features) •
[Tech Stack](#%EF%B8%8F-tech-stack) •
[Roadmap](#%EF%B8%8F-roadmap) •
[Documentation](#-documentation) •
[License](#-license)

</div>

---

## 🪖 About

**Small Caliber** is about small tanks in small, detailed worlds. Drive in
any direction, aim the turret on its own, use the
landscape as cover and take apart whatever the enemy sends.

At its heart the project is a graphics engine: a Direct3D 12 renderer written
from the ground up, without a game engine or a graphics framework, and meant to
be read and learned from.

> [!NOTE]
> The game is at an early stage: the first of 30 levels can be played from its start to victory or
> defeat, with one kind of enemy. There is no menu yet. The [roadmap](Documentation/ROADMAP.md) shows what comes next.

**Try it:** download the archive from
[Releases](https://github.com/demianblogan/Small_Caliber/releases), unpack it and
start `SmallCaliber.exe`. It needs Windows 10 or 11 and a video card with
Direct3D 12 (feature level 12_0, Shader Model 6.6). F1 opens the developer
console.

| Action          | Keyboard and mouse | Gamepad     |
|-----------------|--------------------|-------------|
| Drive           | W, A, S, D         | Left stick  |
| Aim the turret  | Mouse              | Right stick |
| Fire            | Left mouse button  | Right trigger |
| Turn to aim     | Space, held        | Left trigger, held |
| Zoom            | Mouse wheel        | Press the right stick |
| Missions        | Tab                | Up on the D-pad |
| Window / screen | Alt+Enter          |             |

## 📸 Screenshots

**0.5 First Battle**: enemies that see, hear and chase, shots, fire and wrecks

![The blue tank fires at many red tanks around it; some of them burn or are black wrecks](Documentation/Screenshots/v0.5.0/FirstBattle.jpg)

**0.4 Living World**: a summer meadow with grass, trees and a brook, made in the editor of the game

![The blue tank drives over a meadow with flowers to a brook; dust and tracks behind it](Documentation/Screenshots/v0.4.0/TheScouts.jpg)

**0.3 Light**: a sunny day with soft shadows, light of the sky and smooth edges

![The blue tank at the NO ENTRY tape on a sunny day; the brick blocks and walls throw soft shadows](Documentation/Screenshots/v0.3.0/TestGround.png)

**0.2 First Drive**: the tank drives and aims, stops at walls and at the edge of the level

![The blue tank at a red and white tape with the words NO ENTRY, aiming past a brick block](Documentation/Screenshots/v0.2.0/TestGround.png)

**0.1 Foundation**: the first tank, drawn by the new Direct3D 12 renderer

![A blue tank with chipped paint and muddy tracks, seen from above](Documentation/Screenshots/v0.1.0/FirstTank.png)

## 🎯 Planned Features

<table>
<tr>
<td width="50%" valign="top">

### 🕹️ Gameplay
- **Free driving**: the hull turns through 360°, the turret follows the mouse
- **Keyboard and mouse, or a gamepad**
- **[Enemies](Documentation/ENEMIES.md) with their own tactics**, from ordinary
  tanks to artillery and teleporters
- **30 levels** in six places, with different missions and a story
- **Local co-op** for two on one screen
- **A level editor** inside the game

</td>
<td width="50%" valign="top">

### 🎨 Presentation
- **Detailed models in bright colors**
- **Modern lighting**: HDR, physically based materials, soft shadows
- **Smooth edges**: TAA, FSR or DLSS
- **Different landscapes**, each with its own look
- **Time of day**: morning, day, evening and night
- **Weather** that is seen and also changes how tanks drive and see
- **Destruction**: tanks fly apart, fences are crushed, trees break

</td>
</tr>
</table>

## 🛠️ Tech Stack

The planned technologies; each is added when it is first needed.

| Area            | Technology                                              |
|-----------------|---------------------------------------------------------|
| Language        | C++23 (MSVC, `/W4 /WX`)                                 |
| Graphics        | Direct3D 12 · Agility SDK · HLSL, Shader Model 6.6 · DXC |
| Platform        | SDL3: window, input, gamepads                           |
| Architecture    | ECS with EnTT                                           |
| Math            | glm                                                     |
| Physics         | Box2D 3                                                 |
| Audio           | miniaudio                                               |
| Models          | Blender scripts · glTF 2.0 via cgltf                    |
| Interface       | RmlUi for the game · Dear ImGui for the tools           |
| Build           | CMake · vcpkg · GitHub Actions                          |
| Testing         | GoogleTest · CTest                                      |

## 🗺️ Roadmap

| Version | Milestone         | Status |
|:-------:|-------------------|:------:|
| **0.1** | **Foundation**    | ✅     |
| **0.2** | **First Drive**   | ✅     |
| **0.3** | **Light**         | ✅     |
| **0.4** | **Living World**  | ✅     |
| **0.5** | **First Battle**  | ✅     |
| 0.6     | First Campaign    | 💭     |
| 0.7     | Desert            | 💭     |
| 0.8     | Winter            | 💭     |
| 0.9     | Ruined City       | 💭     |
| 0.10    | Fifth Place       | 💭     |
| 0.11    | Finale            | 💭     |
| 0.12    | Together          | 💭     |
| 1.0     | Release           | 💭     |

<sub>✅ done · 🔨 in progress · ⏳ planned · 💭 sketch, details in [ROADMAP.md](Documentation/ROADMAP.md)</sub>

## 📚 Documentation

| Document                                               | What's inside                                  |
|--------------------------------------------------------|------------------------------------------------|
| 🗺️ [Roadmap](Documentation/ROADMAP.md)                 | Versions, branches and their steps             |
| 📖 [Game Design](Documentation/DESIGN.md)              | What the game is, and what is still open       |
| 💥 [Enemies](Documentation/ENEMIES.md)                 | Every enemy, its numbers and behavior          |
| 🌦️ [Levels](Documentation/LEVELS.md)                   | Places, time of day and weather of the levels  |
| 🎨 [Art Direction](Documentation/ART_DIRECTION.md)     | Style, colors, light and rules for models      |
| 🏛️ [Architecture](Documentation/ARCHITECTURE.md)       | Modules, dependency rules, renderer, libraries |
| 📦 [Assets](Documentation/ASSETS.md)                   | Files made by others and their licenses        |
| 🧩 [Third-Party Software](Documentation/THIRD_PARTY.md) | Libraries, their versions and licenses        |
| 🔨 [Building](Documentation/BUILDING.md)               | Requirements, building and running the tests   |
| ✍️ [Code Style](Documentation/CODE_STYLE.md)           | Naming, formatting and C++/HLSL conventions    |
| 🌿 [Git Conventions](Documentation/GIT_CONVENTIONS.md) | Branches, commits, pull requests, versions     |

## 📜 License

The source code is licensed under the
**[PolyForm Noncommercial License 1.0.0](LICENSE.md)**: you are welcome to read,
study and modify it for any noncommercial purpose. Work of others keeps its own
licenses, see [Third-Party Software](Documentation/THIRD_PARTY.md) and
[Assets](Documentation/ASSETS.md).

---

<div align="center">

Made by **Alone Bull**

</div>
