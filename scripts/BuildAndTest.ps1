# Generates the projects, builds them, runs the unit tests and smoke-tests the application.
#   scripts\BuildAndTest.ps1                         all configurations
#   scripts\BuildAndTest.ps1 -Configuration Debug    just one
param(
    [ValidateSet('Debug', 'Release', 'Dist')]
    [string[]]$Configuration = @('Debug', 'Release', 'Dist'),
    [switch]$SkipSmokeTest
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'Visual Studio 2026 is not installed.' }
$msbuild = & $vswhere -latest -prerelease -products * -version '[18.0,19.0)' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -find 'MSBuild\Current\Bin\amd64\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'Visual Studio 2026 with the C++ desktop workload is not installed.' }

& "$PSScriptRoot\Setup.bat" --no-pause
if ($LASTEXITCODE -ne 0) { throw 'Generating the projects failed.' }

foreach ($config in $Configuration) {
    Write-Host "`n=== $config ==="
    & $msbuild "$root\MABRender.sln" "/p:Configuration=$config" '/p:Platform=x64' /m /nologo /v:minimal
    if ($LASTEXITCODE -ne 0) { throw "$config build failed." }

    $bin = "$root\bin\$config-windows-x86_64"
    & "$bin\MABRenderTests\MABRenderTests.exe"
    if ($LASTEXITCODE -ne 0) { throw "$config tests failed." }

    if ($SkipSmokeTest) { continue }

    # Any "[vulkan]" line is an error or, in Debug, a complaint from the validation layer
    $directory = "$bin\MABRender"
    $process = Start-Process "$directory\MABRender.exe" '--smoke-test' -WorkingDirectory $directory -PassThru `
        -RedirectStandardError "$directory\stderr.txt" -RedirectStandardOutput "$directory\stdout.txt"
    $null = $process.Handle # Keeps ExitCode available after the process ends
    if (-not $process.WaitForExit(60000)) {
        $process.Kill()
        throw "$config smoke test timed out: $(Get-Content "$directory\stderr.txt" -TotalCount 5)"
    }
    $errors = Select-String -Path "$directory\stderr.txt" -SimpleMatch '[vulkan]' -Context 0, 1
    if ($process.ExitCode -ne 0 -or $errors) {
        $errors | Select-Object -First 5 | Out-String | Write-Host
        throw "$config smoke test failed with exit code $($process.ExitCode) and $(@($errors).Count) Vulkan message(s)."
    }
    Write-Host "$config smoke test passed"
}

Write-Host "`nAll builds and tests passed."
