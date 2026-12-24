-- The bundled premake predates Visual Studio 2026. Derive a "vs2026" action from
-- "vs2022"; this is skipped once premake ships its own.
if not premake.action.get("vs2026") then
   local action = {}
   for key, value in pairs(premake.action.get("vs2022")) do
      action[key] = value
   end

   action.trigger = "vs2026"
   action.shortname = "Visual Studio 2026"
   action.description = "Generate Visual Studio 2026 project files"
   action.toolset = "msc-v145"

   action.vstudio = {}
   for key, value in pairs(premake.action.get("vs2022").vstudio) do
      action.vstudio[key] = value
   end
   action.vstudio.versionName = "Version 18"

   newaction(action)
end
