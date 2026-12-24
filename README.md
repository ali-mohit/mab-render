# MAB Renderer

A simple CPU ray tracer for spheres, displayed with Vulkan and Dear ImGui.

## Requirements

- Windows, x64
- Visual Studio 2026 with the "Desktop development with C++" workload (toolset v145)
- The [Vulkan SDK](https://vulkan.lunarg.com/sdk/home): `winget install --id KhronosGroup.VulkanSDK`

## Build

```powershell
git clone --recursive git@github.com:ali-mohit/mab-render.git
```

Run `scripts\Setup.bat` to generate `MABRender.sln`, then open it in Visual Studio. Run it again after adding
or removing source files: projects are generated from the `premake5.lua` files and are not in git.

To generate, build and test every configuration from the command line:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\BuildAndTest.ps1
```

## Controls

Hold the right mouse button over the viewport to look around, and move with W, A, S, D, Q (down) and E (up).

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how it works, its limits and the roadmap.
