-- WalnutExternal.lua

-- Resolved by MSBuild at build time, so generated projects never contain a
-- machine-specific SDK path. See Directory.Build.props in the repository root.
VULKAN_SDK = "$(VULKAN_SDK)"

IncludeDir = {}
IncludeDir["VulkanSDK"] = "%{VULKAN_SDK}/Include"
IncludeDir["glm"] = "../vendor/glm"

LibraryDir = {}
LibraryDir["VulkanSDK"] = "%{VULKAN_SDK}/Lib"

Library = {}
Library["Vulkan"] = "%{LibraryDir.VulkanSDK}/vulkan-1.lib"

group "Dependencies"
   include "vendor/imgui"
   include "vendor/glfw"
group ""

group "Core"
include "Walnut"
group ""