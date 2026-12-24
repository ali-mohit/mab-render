@echo off
setlocal
pushd "%~dp0.."

if not exist Walnut\vendor\imgui\premake5.lua (
	git submodule update --init --recursive || goto :failed
)

Walnut\vendor\bin\premake5.exe vs2026 || goto :failed

popd
if not "%~1"=="--no-pause" pause
exit /b 0

:failed
popd
if not "%~1"=="--no-pause" pause
exit /b 1
