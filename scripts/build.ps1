param([switch]$Verify, [switch]$Smoke, [string]$SdkRoot)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
if (-not $SdkRoot) {
    if ($env:VULKAN_SDK -and (Test-Path "$env:VULKAN_SDK/cmake/SDL3Config.cmake")) { $SdkRoot = $env:VULKAN_SDK }
    else { $SdkRoot = (Get-ChildItem C:/VulkanSDK -Directory | Sort-Object Name -Descending | Where-Object { Test-Path "$($_.FullName)/cmake/SDL3Config.cmake" } | Select-Object -First 1).FullName }
}
if (-not $SdkRoot -or -not (Test-Path "$SdkRoot/cmake/SDL3Config.cmake")) { throw 'Pass -SdkRoot with a Vulkan SDK containing SDL3.' }
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
$cmakeExe = if ($cmakeCommand) { $cmakeCommand.Source } else { 'C:/Program Files/CMake/bin/cmake.exe' }
if (-not (Test-Path -LiteralPath $cmakeExe)) { throw 'CMake 3.24+ is required.' }
$vswhereExe = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
if (-not (Test-Path $vswhereExe)) { throw 'Visual Studio Installer / MSVC Build Tools is required.' }
$vsRoot = & $vswhereExe -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsRoot) { throw 'MSVC x64 tools were not found.' }
$ninjaCommand = Get-Command ninja -ErrorAction SilentlyContinue
if (-not $ninjaCommand) { throw 'Ninja is required on PATH.' }
$buildRoot = Join-Path $projectRoot 'build'
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
# A command file keeps quoting and the compiler environment in one Windows shell.
$commandFile = Join-Path $buildRoot 'build-local.cmd'
@"
@echo off
call "$vsRoot\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
"$cmakeExe" -S "$projectRoot" -B "$buildRoot" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL3_DIR="$SdkRoot/cmake" -DCMAKE_MAKE_PROGRAM="$($ninjaCommand.Source)"
if errorlevel 1 exit /b %errorlevel%
"$cmakeExe" --build "$buildRoot"
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $commandFile -Encoding ascii
& cmd.exe /d /c "`"$commandFile`""
if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
if ($Verify -or $Smoke) {
    & $cmakeExe -E chdir $buildRoot (Join-Path (Split-Path $cmakeExe) 'ctest.exe') --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Behavior tests failed.' }
}
if ($Smoke) {
    $qaRoot = Join-Path $buildRoot 'qa'
    New-Item -ItemType Directory -Path $qaRoot -Force | Out-Null
    $app = Start-Process -FilePath "$buildRoot/bin/joystick.exe" -ArgumentList @('--smoke', '--data-dir', "`"$qaRoot`"") -WindowStyle Hidden -PassThru
    if (-not $app.WaitForExit(30000)) { $app.Kill(); throw 'GPU smoke check timed out.' }
    if ($app.ExitCode -ne 0) { throw "GPU smoke check failed: $($app.ExitCode). See $qaRoot/joystick.log" }
    Get-Content -LiteralPath "$qaRoot/joystick.log"
}
Write-Host "Ready: $buildRoot/bin/joystick.exe"
