-- Renderer tests. Deliberately independent of Walnut, Vulkan and ImGui.
project "MABRenderTests"
   kind "ConsoleApp"
   language "C++"
   cppdialect "C++17"
   staticruntime "off"

   files
   {
      "src/**.h", "src/**.cpp",
      "../MABRender/Camera.h", "../MABRender/Camera.cpp",
      "../MABRender/Renderer.h", "../MABRender/Renderer.cpp",
      "../MABRender/Ray.h", "../MABRender/Rng.h",
      "../MABRender/Scene.h", "../MABRender/Utilities.h",
   }

   includedirs
   {
      "../MABRender",
      "../Walnut/vendor/glm",
   }

   targetdir ("../bin/" .. outputdir .. "/%{prj.name}")
   objdir ("../bin-int/" .. outputdir .. "/%{prj.name}")

   filter "system:windows"
      systemversion "latest"

   filter "configurations:Debug"
      runtime "Debug"
      symbols "On"

   filter "configurations:Release or Dist"
      runtime "Release"
      optimize "On"
      symbols "On"
