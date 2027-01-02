# Third-Party Software

Every library and tool the project uses, with its license. A library is added
here in the same pull request that adds it to `vcpkg.json`. Files such as fonts
are listed in [ASSETS.md](ASSETS.md).

## Shipped with the game

Their licenses are in the folder `Licenses/` of the archive that players
download. The list for it is in `CMake/Packaging.cmake`, so a new library gets a
line there too.

| Library                   | Version    | License                | Purpose                                     | Website                                                          |
|---------------------------|------------|------------------------|---------------------------------------------|------------------------------------------------------------------|
| AMD FSR SDK               | 2.4.0      | AMD license, MIT for the headers | Smoothing the picture, `FSR/*.dll`   | https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK       |
| Box2D                     | 3.2.0      | MIT                    | Collisions                                  | https://github.com/erincatto/box2d                               |
| cgltf                     | 1.15       | MIT                    | Reading models                              | https://github.com/jkuhlmann/cgltf                               |
| D3D12 Memory Allocator    | 3.3.1      | MIT                    | Memory of the video card                    | https://gpuopen.com/d3d12-memory-allocator/                      |
| Dear ImGui                | 1.93.1     | MIT                    | The developer console                       | https://github.com/ocornut/imgui                                 |
| DirectX 12 Agility SDK    | 1.621.0    | Microsoft license      | Direct3D 12 itself, `D3D12/D3D12Core.dll`   | https://devblogs.microsoft.com/directx/directx12agility/         |
| DirectX-Headers           | 1.621.0    | MIT                    | Declarations and helpers of Direct3D 12     | https://github.com/microsoft/DirectX-Headers                     |
| EnTT                      | 4.0.0      | MIT                    | Entities and components of a level          | https://github.com/skypjack/entt                                 |
| fmt                       | 12.2.1     | MIT                    | Formatting of text inside spdlog            | https://github.com/fmtlib/fmt                                    |
| glm                       | 1.0.3      | MIT                    | Vectors and matrices                        | https://github.com/g-truc/glm                                    |
| JSON for Modern C++       | 3.12.0     | MIT                    | Reading and writing settings                | https://github.com/nlohmann/json                                 |
| miniaudio                 | 0.11.26    | MIT-0 or Public Domain | Playing sounds                              | https://miniaud.io                                               |
| NVIDIA DLSS SDK           | 310.9.16   | NVIDIA RTX SDKs license | Smoothing the picture, `DLSS/nvngx_dlss.dll` | https://github.com/NVIDIA/DLSS                            |
| SDL                       | 3.4.22     | Zlib                   | The window and input                        | https://www.libsdl.org                                           |
| spdlog                    | 1.17.0     | MIT                    | The log                                     | https://github.com/gabime/spdlog                                 |
| stb_image, stb_image_write | 2026-08-02 | MIT or Public Domain   | Reading and writing PNG pictures           | https://github.com/nothings/stb                                  |

FSR and DLSS are not in vcpkg: `CMake/FSR.cmake` and `CMake/DLSS.cmake` download the
signed files of AMD and NVIDIA and check their hashes. They are not in the repository. The
license of NVIDIA allows giving its files to others only as a part of the game. The library
contains software of others; its notices are in `Documentation/Licenses/DLSSComponents.txt`,
copied from the manual of NVIDIA.

This software contains source code provided by NVIDIA Corporation. NVIDIA, GeForce RTX and
DLSS are trademarks of NVIDIA Corporation, which neither made nor checked this game.

The C++ runtime of Microsoft (`msvcp140.dll`, `vcruntime140.dll` and others) lies
next to the game too, as the license of Visual Studio allows.

## Used only for development

| Tool                      | Version    | License                | Purpose                                     | Website                                                          |
|---------------------------|------------|------------------------|---------------------------------------------|------------------------------------------------------------------|
| Blender                   | 5.2        | GPL                    | Making the models with scripts              | https://www.blender.org                                          |
| CMake                     | 3.31 or newer | BSD-3-Clause        | The build                                   | https://cmake.org                                                |
| DirectX Shader Compiler   | 2026-11-26 | LLVM (NCSA)            | Compiling the shaders                       | https://github.com/microsoft/DirectXShaderCompiler               |
| DirectXTex                | 2026-12-14 | MIT                    | Compressing the textures in the build       | https://github.com/microsoft/DirectXTex                          |
| GoogleTest                | 1.18.0     | BSD-3-Clause           | Unit tests                                  | https://github.com/google/googletest                             |
| Tracy                     | 0.15.0     | BSD-3-Clause           | Profiler, only in the preset `windows-msvc-profiler` | https://github.com/wolfpld/tracy                        |
| vcpkg                     | see `vcpkg.json` | MIT              | Getting the libraries                       | https://github.com/microsoft/vcpkg                               |
