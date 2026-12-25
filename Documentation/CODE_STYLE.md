# Code Style

Rules for all C++ and HLSL code in this repository. Formatting is enforced by
[`.clang-format`](../.clang-format); everything else is enforced by review.
New rules are added to the end of the relevant section when a deviation is
found during review.

## 1. Language and tooling

- **C++23**, MSVC, warning level **`/W4`**, warnings are treated as errors.
- Source files are **UTF-8 without BOM** (`/utf-8` compiler flag).
- Code, comments, identifiers, log messages and docs are in **English**.
- Format with clang-format before committing
  (Visual Studio: *Ctrl+K, Ctrl+D*, or format on save). CI checks it with
  `Tools/Formatting/CheckFormat.ps1`; `-Fix` formats every file.

## 2. Files and folders

| Item                 | Rule                                  | Example                              |
|----------------------|---------------------------------------|--------------------------------------|
| Header               | `.h`                                  | `SwapChain.h`                        |
| Source               | `.cpp`                                | `SwapChain.cpp`                      |
| Code file name       | PascalCase, named after its main type | `SwapChain.h`                        |
| Folder (any)         | PascalCase, full words (see below)    | `SourceCode/Renderer/`, `Assets/Textures/` |
| Shader               | PascalCase + `.hlsl`                  | `Mesh.hlsl`                          |
| Shared shader code   | PascalCase + `.hlsli`                 | `Lighting.hlsli`                     |
| Asset and data file  | PascalCase                            | `Tanks.json`, `PlayerTank.glb`       |
| Tests                | `<TestedFile>Tests.cpp`               | `TankMovementTests.cpp`              |

- **Folders use full words, not industry abbreviations**: `SourceCode`, not
  `src`; `Documentation`, not `docs`; `Binaries`, not `bin`. Readability comes
  first. The only exceptions are names fixed by tools (`.github/`) and
  screenshot folders, which are named after the release tag
  (`Documentation/Screenshots/v0.1.0/`).
- **Code in `ThirdParty/` is not ours** and does not follow this guide: its
  file names, formatting and identifiers stay exactly as delivered, so it can
  be replaced by a newer version at any time. Only the folder names follow our
  rules (`ThirdParty/EnTT`).
- One main type per header. Small helper types that belong to it may live in
  the same file.
- Headers use `#pragma once`.
- **Headers contain only declarations; definitions go to the `.cpp`**, even
  for trivial one-line functions such as getters. Exceptions: templates and
  `constexpr` functions (the compiler must see their bodies), and `= default` /
  `= delete`, which are not bodies.

## 3. Naming

| Entity                              | Style                  | Example                            |
|-------------------------------------|------------------------|------------------------------------|
| Namespace                           | PascalCase             | `SmallCaliber::Renderer`           |
| Class, struct, enum, alias, concept | PascalCase             | `SwapChain`, `EntityID`            |
| Template parameter                  | PascalCase             | `template <typename Component>`    |
| Function, method (any)              | PascalCase             | `LoadTexture()`, `Update()`        |
| Local variable, parameter           | camelCase              | `deltaTime`, `vertexCount`         |
| Private/protected data member       | `m_` + camelCase       | `m_frameIndex`, `m_health`         |
| Public field of a plain struct      | camelCase, no prefix   | `position`, `health`               |
| Constant (incl. `constexpr`)        | PascalCase, no prefix  | `MaxPointLights`                   |
| Enum class value                    | PascalCase             | `WindowMode::Borderless`           |

- **Abbreviations are always written in capitals**, in every kind of name,
  including local variables: `GPUBuffer`, `LoadJSON()`, `HUDLayer`,
  `m_entityID`, `playerHUD`, `JSONText`, `ID`, `SDLLibrary` (a local
  variable), `m_SDLLibrary`.
- **Booleans** (variables, members, parameters and constants) follow one of
  three patterns depending on what they mean:

  | Meaning                         | Pattern                                                              | Examples                                   |
  |---------------------------------|----------------------------------------------------------------------|--------------------------------------------|
  | Describes a state of something  | `is`/`are`/`was`/`were`/`have`/`had` + *noun (optional)* + **adjective** | `isReloading`, `isGateOpen`, `areEnemiesAlerted`, `wasLevelCompleted` |
  | An action that has to be done   | `needTo` + **verb**                                                  | `needToSaveSettings`, `NeedToTruncateFile` |
  | An action that has been done    | **noun** + **verb in the past tense**                                | `levelLoaded`, `shellFired`, `buttonPressed` |
- **Functions and methods start with a verb**: `CreateWindow()`,
  `ApplyDamage()`, `GetLogger()`, `ConvertToString()` — not `LoggerFor()` or
  `ToString()`. Exceptions:
  - functions that check a state and return `bool` follow the boolean
    patterns above (`IsLevelEnabled()`);
  - `FixedUpdate()` — the per-tick update of the main loop, named like in
    Unity because the term is well known in game engines.
- Getters use `Get`, setters use `Set`: member `m_width` → `GetWidth()`,
  `SetWidth(int)`; `SetVSyncEnabled(bool)`.
- Macros are avoided. Where nothing else works (for example, profiler zones that
  must disappear from a release build), they are written in `UPPER_SNAKE_CASE`
  with parentheses, like a function call: `PROFILE_ZONE();`.
- No Hungarian notation (`iCount`, `pData`, `strName`).
- The root namespace is `SmallCaliber`. Every module has a nested namespace
  matching its folder: `SourceCode/Renderer/` → `SmallCaliber::Renderer`.
  The only exception is the class `Application` (folder `Application/`), which
  lives in the root namespace `SmallCaliber` to avoid
  `SmallCaliber::Application::Application`.
- Implementation details that must be visible in a header (for example,
  functions called by a template) go into a nested `Internal` namespace and
  are not called from outside the module. Details that do not need to be in a
  header live in an anonymous namespace in the `.cpp`.
- ECS components are named with a noun, without a `Component` suffix
  (`Transform`, `Turret`); systems are functions named by what they do
  (`MoveTanks`, `DrawMeshes`).

## 4. Formatting

Handled by clang-format. The main choices:

- 4 spaces, no tabs. Line limit **127** columns. A statement that fits into
  127 columns stays on one line; only a longer one is wrapped.
- **Allman** braces — every brace on its own line.
  Exception: the opening brace of a braced initializer list stays on the same
  line (`std::array names{`, `LogSettings{`). It starts an expression, not a
  block of code, and clang-format cannot move it.
- Contents of a namespace are **indented**.
- Pointer and reference bind to the type: `int* ptr`, `const Mesh& mesh`.
- `if`/`for`/`while` with a **single statement** have no braces; with two or
  more statements braces are required.
- A `return` that follows other statements in the same block is separated
  from them by a blank line (a comment that belongs to the `return` stays
  directly above it). A `return` that is the only statement of its block has
  no blank line.
- An **empty function body** is written as `{}` on its own line under the
  signature (or under the constructor initializer list).
- In a class declaration, the groups *copy operations*, *move operations* and
  *destructor* are separated by blank lines.

```cpp
// EventHandle.h
namespace SmallCaliber::Renderer
{
    class EventHandle
    {
    public:
        explicit EventHandle(HANDLE handle) noexcept;

        EventHandle(const EventHandle&) = delete;
        EventHandle& operator=(const EventHandle&) = delete;

        EventHandle(EventHandle&& other) noexcept;
        EventHandle& operator=(EventHandle&& other) noexcept;

        ~EventHandle();

        [[nodiscard]] HANDLE GetHandle() const noexcept;

        void Wait() const;

    private:
        HANDLE m_handle = nullptr;
    };
}

// EventHandle.cpp
namespace SmallCaliber::Renderer
{
    EventHandle::EventHandle(HANDLE handle) noexcept
        : m_handle(handle)
    {}

    HANDLE EventHandle::GetHandle() const noexcept
    {
        return m_handle;
    }

    void EventHandle::Wait() const
    {
        if (m_handle == nullptr)
            return;

        WaitForSingleObject(m_handle, INFINITE);
    }
}
```

## 5. Includes

Order, separated by a blank line (clang-format sorts inside groups):

1. The matching header (in a `.cpp`).
2. Project headers — quotes, path from `SourceCode/`: `#include "Renderer/Mesh.h"`.
3. Third-party and Windows headers, angle brackets: `#include <glm/glm.hpp>`,
   `#include <d3d12.h>`.
4. Standard library headers: `#include <vector>`.

- Include what you use; do not rely on transitive includes.
- Prefer forward declarations in headers when a full type is not needed.

## 6. Modern C++ usage

**Ownership and resources**

- No raw `new`/`delete`. Use values, `std::unique_ptr`, rarely
  `std::shared_ptr` (only for truly shared ownership).
- Raw pointers and references are **non-owning** only.
- Every resource (Direct3D objects, Windows and SDL handles, files) is
  wrapped in an **RAII** type. Such wrappers are **move-only**: copy is deleted,
  move transfers the resource and empties the source.
- COM objects are held in `Microsoft::WRL::ComPtr`; `AddRef` and `Release` are
  never called by hand.

**Functions and classes**

- `const` everything that can be `const`.
- `[[nodiscard]]` on functions whose result must not be ignored.
- `noexcept` on move operations, destructors and trivial getters.
- `override` on overridden virtual functions; `final` when inheritance is not
  intended. Constructors with one argument are `explicit`.
- Default member initializers instead of initializing in constructors when
  possible: `float m_speed = 5.0f;`.
- `auto` when the type is obvious from the right side or is noise
  (iterators, lambdas); spell the type when it carries meaning.
- `enum class` only, never plain `enum`.
- `switch`: no empty `default: break;` — values that are not listed are simply
  skipped anyway. A `default` is written only when it does something (returns
  a fallback value, logs, …). A `switch` over our own `enum class` lists every
  value and has **no** `default`, so the compiler warns when a new value is
  added to the enum and a `switch` misses it.
- Fixed-width integers (`std::uint32_t`, `std::int16_t`) for data with a
  defined size (file formats, GPU data); `int`/`std::size_t` otherwise.
- `std::string_view` / `std::span` for non-owning parameters.
- **Explicit checks, no implicit conversion to `bool`**: pointers (raw and
  smart) are compared with `nullptr`, `std::optional` is checked with
  `has_value()`.
  `if (logger != nullptr)`, `if (texture.has_value())` — not `if (logger)`,
  `if (texture)`.

**Errors**

- **Programmer errors** (broken invariants) → assertions (active in Debug).
  A precondition written in a comment ("ticksPerSecond must be greater than
  0") gets an `assert` at the start of the function when it is cheap to check
  and breaking it would cause NaN, a Direct3D error or memory access out of
  bounds: `assert(ticksPerSecond > 0);`. Checks at compile time use
  `static_assert`.
- **Recoverable errors** (missing file, bad JSON, shader compile error) →
  return `std::expected<T, Error>`.
- **Fatal startup errors** (no Direct3D 12 device) → log and exit with a message box.
- Exceptions are not thrown by our code. Exceptions from third-party libraries
  (e.g. nlohmann-json) are caught at the boundary where the library is used.
- Every `HRESULT` is checked. A failure is logged with the name of the call and
  its code in hexadecimal, then handled by the rules above.

**Direct3D 12**

- Direct3D and DXGI types and calls (`ID3D12*`, `IDXGI*`) appear only inside
  the `Renderer` module. The rest of the code talks to the renderer's
  high-level API. There is no graphics-API abstraction layer (RHI):
  Direct3D 12 is the only backend.
- The debug layer is on in Debug builds, and its errors and warnings are fixed
  like compiler warnings: a finished change produces none.
- Every Direct3D object gets a readable name (`SetName`), so messages of the
  debug layer and captures in RenderDoc and PIX can be read.
- An object still used by the GPU is not destroyed or overwritten: its release
  waits for the fence of the last frame that uses it.

## 7. Comments

- Comments explain **why**, not what. Good names explain what.
- Non-trivial math and library calls whose purpose is not obvious (Direct3D 12
  above all) get a short explanation: the code should be readable without the
  documentation of the library beside it.
- Comments use `//` only (no `///`, no `/* */` for documentation).
- Public API in headers gets a short `//` comment when its behaviour is not
  obvious from the name.
- `// TODO(Module): ...` for known unfinished work; do not leave commented-out
  code.

## 8. Units and coordinate system

- Distances in **meters**, time in **seconds**, angles in **radians**
  (convert degrees only at the boundary: UI, config files).
- World space is **right-handed, Y-up**, −Z is forward: the glm convention. The
  ground of a level is the XZ plane. Data from other conventions is converted
  once, at load time.
- Clip space depth goes from 0 to 1, as Direct3D expects
  (`GLM_FORCE_DEPTH_ZERO_TO_ONE`). It is reversed: 1 is near, 0 is far.
- Front faces are counter-clockwise, as in glTF.
- Direction constants say which space they are in: `World…` is an axis of the
  world (`WorldUp`), `Local…` a direction in an object's own coordinates
  (`LocalForward` = (0, 0, −1)), which is turned by the object's rotation to get
  its direction in the world.

## 9. HLSL

- Shader Model **6.6**, compiled with DXC, warnings are treated as errors.
- One `.hlsl` file holds all stages of one pass. Entry points are named after
  their stage: `VertexMain`, `PixelMain`, `ComputeMain`.
- Functions PascalCase, locals and parameters camelCase, the same as in C++.

| Kind                                     | Style                     | Example                         |
|------------------------------------------|---------------------------|---------------------------------|
| Struct                                   | PascalCase                | `VertexInput`, `ObjectConstants`|
| Field of a struct                        | camelCase                 | `position`, `texCoord`          |
| Global resource (buffer, texture, sampler) | PascalCase              | `Object`, `LinearSampler`       |
| Constant (`static const`)                | PascalCase                | `MaxPointLights`                |
| System semantic                          | As in the documentation   | `SV_Position`, `SV_Target0`     |
| Own semantic                             | UPPER_SNAKE_CASE          | `POSITION`, `TEXCOORD`          |

- The outputs of a stage are always fields of a struct, never a semantic after
  the function: `float4 PixelMain() : SV_Target` is moved to a second line by
  clang-format, which does not know HLSL.
- `ComputeMain` with its `[numthreads(...)]` stands between
  `// clang-format off` and `// clang-format on` for the same reason. It is kept
  short: the work is done in ordinary functions above it.
- Every global resource has an explicit `register(...)`.
- Constants are declared as `ConstantBuffer<T>`, not as a `cbuffer` block, so
  their fields are always read through a name.
- Textures and buffers are taken from the descriptor heap by index
  (`ResourceDescriptorHeap`), not bound to registers one by one.
- Matrices are column-major and vectors are columns, as in glm:
  `mul(matrix, vector)`.

```hlsl
// TexturedMesh.hlsl
struct ObjectConstants
{
    float4x4 worldViewProjection;
    uint albedoTextureIndex;
};

ConstantBuffer<ObjectConstants> Object : register(b0);
SamplerState LinearSampler : register(s0);

struct VertexInput
{
    float3 position : POSITION;
    float2 texCoord : TEXCOORD;
};

struct PixelInput
{
    float4 position : SV_Position;
    float2 texCoord : TEXCOORD;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    PixelInput output;
    output.position = mul(Object.worldViewProjection, float4(input.position, 1.0));
    output.texCoord = input.texCoord;

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    Texture2D<float4> albedoTexture = ResourceDescriptorHeap[Object.albedoTextureIndex];

    PixelOutput output;
    output.color = albedoTexture.Sample(LinearSampler, input.texCoord);

    return output;
}
```

## 10. Data files (JSON)

- Keys are **snake_case**: `"move_speed": 7.5`.
- Units follow section 8 unless the key says otherwise (`"turn_speed_degrees": 90`).

## 11. Tests

- GoogleTest. One test file per tested unit: `TankMovementTests.cpp`.
- `TEST(Suite, Behavior)`: suite is the tested type, behavior describes the
  expected result in PascalCase: `TEST(TankMovement, DrivesAlongHullDirection)`.
- When tests share setup code, a fixture class named `<TestedType>Test` is used
  with `TEST_F`: `class LogTest : public ::testing::Test`. The `Test` suffix
  avoids clashes with a namespace or class of the same name (`Log`).
- Arrange / Act / Assert, separated by blank lines.
- Tests do not need a Direct3D device. Code that needs one is kept thin so
  the logic around it can be tested separately.

## 12. CMake

- Commands, functions and variables of our own follow CMake's convention:
  lowercase snake_case with the `small_caliber_` prefix for functions
  (`small_caliber_set_compiler_options`), UPPER_SNAKE for variables
  (`GENERATED_DIR`).
- Target names are PascalCase: `SmallCaliberCore`, `SmallCaliberTests`.
- Source files are listed explicitly — no `file(GLOB ...)`.
- Compiler options and dependencies are set per target
  (`target_compile_options`, `target_link_libraries`), never globally.
