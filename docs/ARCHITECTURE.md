# MAB Renderer: architecture

1. [Building](#1-building)
2. [The project in one page](#2-the-project-in-one-page)
3. [Module map](#3-module-map)
4. [Execution flow of one frame](#4-execution-flow-of-one-frame)
5. [The ray tracer](#5-the-ray-tracer)
6. [Data model: scene, materials, camera, light](#6-data-model-scene-materials-camera-light)
7. [How pixels reach the screen](#7-how-pixels-reach-the-screen)
8. [Tests](#8-tests)
9. [Known limits](#9-known-limits)
10. [Performance](#10-performance)
11. [Roadmap](#11-roadmap)
12. [History: the December 2026 restoration](#12-history-the-december-2026-restoration)

---

## 1. Building

The [README](../README.md) has the steps. How the pieces fit together:

| File | Role |
|---|---|
| `premake5.lua`, `*/premake5.lua` | The source of truth. `.sln` and `.vcxproj` files are generated and git-ignored, so edits made to them in Visual Studio are lost. |
| `scripts/vs2026.lua` | Adds a `vs2026` action (toolset v145) to the bundled premake, which only knows Visual Studio up to 2022. Skipped if premake already has one. |
| `scripts/Setup.bat` | Fetches submodules if missing, then generates the projects. |
| `Walnut/WalnutExternal.lua` | Writes `$(VULKAN_SDK)` into the projects, which MSBuild resolves at build time. No machine-specific path is stored, and updating the SDK does not require regenerating. |
| `Directory.Build.props` / `.targets` | If the process has no valid `VULKAN_SDK` (for example, Visual Studio was open while the SDK was installed), reads it from the registry. If there is still no SDK, stops with a clear message. |
| `scripts/BuildAndTest.ps1` | Generates, builds, runs the tests and smoke-tests the app in every configuration. |

**Walnut** is ordinary source in this repository: TheCherno/Walnut at `3b8e414` plus local changes. Its GLFW, glm and imgui dependencies are submodules pinned to public commits.

| Configuration | Notes |
|---|---|
| Debug | Vulkan validation layer on if installed; messages go to stderr. Slow: about 150 ms per frame. |
| Release | Optimised, with a console window |
| Dist | Optimised, no console window |

---

## 2. The project in one page

A **CPU ray tracer for spheres**, displayed through a Vulkan/ImGui window. The GPU never traces a ray; it only shows a finished image and draws the UI.

- The renderer and application are in `MABRender/`. `Renderer`, `Camera` and `Scene` depend only on glm.
- A framework, **Walnut** (by TheCherno), supplies the window, Vulkan setup, ImGui, input and image upload.
- The structure follows the DXR/Vulkan RT shader stages (`PerPixel` ≈ ray generation, `ClosestHit`, `Miss`), which will help if you move to the GPU.

Although a commit is named "simulate path trace", the algorithm is not a path tracer yet. It is a **recursive-reflection (Whitted-style) tracer with random roughness and progressive accumulation**. [Section 5](#5-the-ray-tracer) explains the difference.

## 3. Module map

```mermaid
flowchart TB
  subgraph APP["MABRender: application"]
    WA["src/WalnutApp.cpp<br/>RendererLayer: UI, owns everything"]
    CC["CameraController<br/>mouse and keyboard"]
  end
  subgraph CORE["MABRender: core, glm only"]
    R["Renderer<br/>trace, shade, accumulate"]
    C["Camera<br/>pose, matrices, pixel to ray"]
    S["Scene.h<br/>Sphere, MaterialDescription"]
    X["Ray.h, Rng.h, Utilities.h"]
  end
  subgraph WAL["Walnut (static lib)"]
    A["Application<br/>window, Vulkan, main loop"]
    I["Image<br/>staging upload"]
    IN["Input"]
  end
  TST["Tests<br/>MABRenderTests"]
  DEP["ImGui 1.87, GLFW, Vulkan SDK, stb_image"]
  WA --> CC & R & C & S & A & I
  CC --> C & IN
  R --> C & S & X
  TST --> CORE
  WAL --> DEP
```

| Module | Responsibility |
|---|---|
| `src/WalnutApp.cpp` | `RendererLayer` owns the scene, camera, renderer and displayed image, builds the default scene and draws the ImGui panels. `CreateApplication` is the hook Walnut calls. |
| `src/DefaultLayout.h` | Panel layout for the first run; ImGui then keeps the user's own in `imgui.ini` (git-ignored). |
| `Renderer` | Buffers, the parallel row loop, tracing, shading and accumulation. Outputs pixels in memory. |
| `Camera` | Position, yaw and pitch; maps a pixel to a world-space ray. |
| `CameraController` | Turns input into camera moves. Takes control only for right-clicks that start over the viewport. |
| `Scene.h` | Plain data: `vector<Sphere>`, `vector<MaterialDescription>`. Spheres refer to materials by index. |
| `Rng.h` | PCG random numbers, one independent stream per pixel and frame. |
| `Utilities.h` | Float colour to RGBA8. |
| Walnut `Application` | GLFW window, Vulkan device, swapchain, dockspace, main loop, deferred resource freeing. Adapted from the ImGui Vulkan example; its state is in file-level globals. |
| Walnut `Image` | A sampled `VkImage` with a staging buffer and an ImGui descriptor set. `SetData` blocks until the GPU copy is done. |

Build order: `GLFW`, `ImGui` → `Walnut` → `MABRender`. `MABRenderTests` stands alone.

## 4. Execution flow of one frame

**Startup:** `main` (`EntryPoint.h`) → `CreateApplication` → `Application::Init` (window, Vulkan, ImGui) → `PushLayer(RendererLayer)` → `Application::Run`.

```mermaid
sequenceDiagram
  participant App as Application::Run
  participant L as RendererLayer
  participant C as CameraController
  participant R as Renderer
  participant G as Vulkan
  App->>App: glfwPollEvents
  App->>L: OnUpdate(ts)
  L->>C: OnUpdate(camera, ts, hovered)
  C-->>L: changed? then ResetFrameIndex
  App->>L: OnUIRender
  L->>L: panels, then ImGui::Image (previous result)
  L->>R: OnResize, Render(scene, camera)
  R->>R: parallel PerPixel and accumulate
  L->>G: Image::SetData (upload, wait on fence)
  App->>G: FrameRender (ImGui draw), FramePresent (vsync)
```

- Rendering happens **inside `OnUIRender`** on the main thread, so a slow render freezes the UI.
- The draw command is recorded before the trace, but the texture is overwritten before the GPU draws it, so you normally see the current frame. On a resize you see the old image for one frame.
- Nothing is rendered while the viewport is smaller than one pixel.
- Presentation is vsync-limited (`FIFO`).

## 5. The ray tracer

### Pixel loop: `Renderer::Render`

`std::for_each(std::execution::par, ...)` over rows. Each pixel writes only its own slots, so there is no data race. `Settings::Multithreaded = false` runs the same code on one thread and gives a bit-identical image, because random numbers depend on the pixel and frame, not on the thread.

**Accumulation** is a running average, with `n = m_FrameIndex`:

```
avg(n) = avg(n-1) * (n-1)/n  +  sample/n
```

It restarts (`n = 1`) when the camera moves, a value is edited or the viewport is resized. With the default scene it only removes noise from roughness. Primary rays are identical every frame, so edges stay jagged.

### Per pixel: `Renderer::PerPixel`

```
color = 0; multiplier = 1
repeat up to 5 times:
    hit = TraceRay(ray)
    miss:  color += sky * multiplier; stop
    color += albedo * max(dot(N, L), 0) * multiplier
    multiplier *= 0.5
    ray = from hit + N * 0.0001, along SampleReflection(dir, N, roughness)
```

`SampleReflection` mirrors the ray around `normalize(N + roughness * random[-0.5, 0.5]^3)`. If that points into the surface, it is mirrored back out. The result always has unit length.

As a formula: `L = Σ 0.5^i · albedo_i · max(N_i·L, 0) + 0.5^k · sky`

So **every surface behaves as a 50 % mirror** with added diffuse light, whatever its material. That is why the pink sphere clearly reflects the horizon.

| | This renderer | A path tracer |
|---|---|---|
| Bounce weight | Constant 0.5 | BRDF × cosine / pdf |
| Colour carried between bounces | No (`multiplier` is a float) | Yes, a `vec3` throughput |
| Bounce direction | Mirror with a jittered normal | Sampled from the BRDF |
| Shadows | None | From light sampling or bounces |
| Converges to a physical answer | No | Yes |

### Intersection: `Renderer::TraceRay`

For each sphere, solve `a t² + 2h t + c = 0` with `a = D·D`, `h = O·D`, `c = O·O − r²` (O relative to the centre), and keep the smallest positive **near** root, `(−h − √(h² − ac)) / a`. This is a linear scan over all spheres for every ray; there is no acceleration structure. The far root is ignored, so a sphere is invisible from inside.

`ClosestHit` computes the position and normal relative to the sphere centre to keep precision, then moves the position back to world space. A miss has `HitDistance = -1`.

## 6. Data model: scene, materials, camera, light

**Scene.** Two flat vectors. The default is a pink sphere (r = 1) on a blue sphere (r = 100) acting as the ground. The UI edits existing entries but cannot add, delete, save or load.

**Materials.** `Albedo` tints diffuse light only. `Roughness` jitters the reflection normal. `Metalic` is shown in the UI but **never read by the renderer**.

**Light.** One directional light, `normalize(-1,-1,-1)`, and a constant sky `(0.6, 0.7, 0.9)`, both hard-coded in `Renderer.cpp`. No shadow rays.

**Camera.** Vertical FOV 45°, starting at (0, 0, 6) facing −Z. Orientation is stored as yaw and pitch, with pitch limited to ±89°. The camera keeps the ray through the bottom-left image corner and the step per pixel in x and y, so any ray is

```
direction = normalize(corner + (x + 0.5) * stepX + (y + 0.5) * stepY)
```

Moving the camera only updates those three vectors. Row 0 is the bottom; the ImGui image flips V to compensate.

**Buffers.** Accumulation (`vec4` per pixel, float) → clamp → `uint32` RGBA8 per pixel → `Walnut::Image`, which the application owns.

## 7. How pixels reach the screen

`Image::SetData`: map the staging buffer → `memcpy` → flush → record barrier, copy, barrier → submit → **wait on a fence**. ImGui then samples the image as a textured quad.

Freed Vulkan objects, including the ImGui descriptor set, go through `SubmitResourceFree`, which delays destruction until the frame index comes round again or the swapchain is rebuilt.

There is no tone mapping or gamma step. Linear values go straight to a UNORM swapchain that the monitor reads as sRGB, so mid-tones look darker and more contrasty than intended.

## 8. Tests

`Tests/src/Main.cpp` is a plain executable without a test framework. It covers hit distances for any ray length, closest-hit selection, reflection length and side, random stream independence, ray directions against the projection matrices, camera limits, exact colours in the default scene, thread independence, accumulation and resizing.

`MABRender.exe --smoke-test` opens the real window, resizes the image 13 000 times (more than the descriptor pool holds) and exits. `BuildAndTest.ps1` fails if it crashes, hangs or prints any Vulkan message; in Debug that includes the validation layer.

Not covered automatically: mouse and keyboard handling, and the panels.

## 9. Known limits

These are missing features rather than defects:

- **Not physically based**, as described in section 5: no shadows, no colour carried between bounces, `Metalic` unused.
- **No anti-aliasing**, and no gamma or tone mapping.
- Spheres only; the scene cannot be extended, saved or loaded from the UI.
- Light, sky, bounce count and bias are constants in `Renderer.cpp`.
- A slow frame blocks the UI, because tracing runs on the main thread.
- Pinned to Dear ImGui 1.87 (2022). It works with Vulkan SDK 1.4.370.

## 10. Performance

Core Ultra 7 255H, 1600×900, Release flags, tracing only. "Before" is commit `fd1278f`. Runs vary by roughly 20 %, more when the machine is busy.

| Case | Before | Now |
|---|---|---|
| Default scene, still camera | 6.4–7.0 ms | 6.7–7.9 ms |
| **Extra cost of each camera move** | **12–24 ms** | **0.0001 ms** |
| 8 spheres | 9–10 ms | 9–10 ms |
| 32 spheres | 19–21 ms | 18–21 ms |
| 128 spheres | 62–72 ms | 56–63 ms |

- Camera moves no longer rebuild a direction for every pixel on one thread.
- The default scene did not get faster: directions are now computed per ray and rough bounces do slightly more work to be correct.
- **Cost still grows with every sphere.** A bounding volume hierarchy (BVH) is needed before meshes or larger scenes.
- `RenderRow` deliberately averages in two steps. The one-expression version cost about 20 ns more per pixel with MSVC because of a store-forwarding stall.
- `Image::SetData` stalls the CPU until the GPU copy finishes.

## 11. Roadmap

**Next: visual quality** (small, contained edits)
- Sub-pixel jitter for anti-aliasing, and gamma correction with simple tone mapping. These give the biggest visual gain for the least work, but change how the current scene looks.
- A headless mode that renders N samples to a PNG.

**A real path tracer**
- `vec3` throughput, emissive materials, cosine-weighted diffuse bounces.
- GGX microfacet BRDF so that `Roughness` and `Metalic` mean something.
- Direct light sampling with shadow rays, then Russian roulette.
- Move the light and sky into `Scene`.

**Scale**
- Triangles, glTF loading, a BVH, textures and scene files.
- Render on a worker thread, in tiles, so the UI stays responsive.

**GPU**
- A Vulkan compute shader first. It reuses the flat scene arrays and needs no special hardware.
- Then `VK_KHR_ray_query` or the ray tracing pipeline, where `PerPixel`, `ClosestHit` and `Miss` map onto shader stages.
- Keep the CPU renderer as the reference image for testing.

## 12. History: the December 2026 restoration

The project had stopped building. Causes and fixes:

| Problem | Fix |
|---|---|
| Vulkan SDK missing; its old path was baked into the generated projects | `$(VULKAN_SDK)`, resolved at build time |
| `Camera.cpp` and `Renderer.cpp` missing from `premake5.lua`, so regenerating broke linking | Listed there |
| Walnut submodule pointed at a commit that was never pushed, so fresh clones failed | Walnut sources moved into this repository |
| Debug aborted without the validation layer | Layer is optional |

Bugs fixed at the same time:

| Bug | Effect |
|---|---|
| Hit distance multiplied by `D·D` instead of divided | At roughness 0.1, 71 % of hits after a ground bounce were off the surface |
| Random engines never seeded | Every thread used the same sequence |
| Rough reflections could enter the surface | 38 % of ground bounces at roughness 1 |
| Descriptor set leaked on each image resize | Abort after about 11 000 resizes |
| Swapchain rebuild did not resize the resource-free queue | Possible out-of-range access |
| Panel widgets chained with `\|\|` | Later widgets vanished while one was dragged |
| Material index and radius accepted any typed value | Out-of-range read |
| Zero-size viewport not handled | Invalid Vulkan image |
| Pitch unlimited, strafe not normalised | Broken view when looking straight up, slower strafing |
| Right-click on a panel moved the camera | Fixed in `CameraController` |
| Rays went through pixel corners | Now through centres |
