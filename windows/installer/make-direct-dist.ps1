<#
.SYNOPSIS
  Builds and packages the open-source standalone overlay ZIP (windows/cronq-direct-win64.zip)
  for college / standard-user PCs: no Admin/UAC, no Launcher, no license key/password, portable .\data\.
#>
param(
  [switch]$AllowCustomVersion
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$WindowsDir = Split-Path -Parent $ScriptDir
$BuildDir = Join-Path $WindowsDir "build"
$DirectDir = Join-Path $WindowsDir "dist-direct"

$VersionFile = Join-Path $WindowsDir "VERSION"
$CronqVersion = if (Test-Path $VersionFile) { (Get-Content $VersionFile -Raw).Trim() } else { "0.6.1" }
if (-not $AllowCustomVersion -and $CronqVersion -notmatch '^(0\.([1-9]|[1-9][0-9])(\.[1-9][0-9]*)?|1\.0)$') {
    throw "Invalid version '$CronqVersion' in windows/VERSION. Use 0.1..0.99 or 1.0 (or pass -AllowCustomVersion)."
}

Write-Host "=== Configuring Direct Standalone build (v$CronqVersion) ==="
cmake -S $WindowsDir -B $BuildDir -A x64 -DCRONQ_WEBVIEW2=ON "-DCRONQ_ALLOW_CUSTOM_VERSION=$(if ($AllowCustomVersion) { 'ON' } else { 'OFF' })"
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed ($LASTEXITCODE)" }

Write-Host "=== Building Direct Standalone targets ==="
cmake --build $BuildDir --config Release --target cronq cronqw
if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)" }

$ReleaseBin = Join-Path $BuildDir "Release"
if (-not (Test-Path $ReleaseBin)) { $ReleaseBin = $BuildDir }

$UiSrc = Join-Path $ReleaseBin "ui"
foreach ($name in @('cronq.exe', 'cronqw.exe', 'WebView2Loader.dll', 'ui\index.html', 'ui\cronq.css', 'ui\cronq.js')) {
    if (-not (Test-Path (Join-Path $ReleaseBin $name) -PathType Leaf)) { throw "Missing build payload: $name" }
}

$Stage = Join-Path $BuildDir 'staging-direct'
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Path $Stage | Out-Null

Copy-Item (Join-Path $ReleaseBin 'cronq.exe') -Destination (Join-Path $Stage 'cronq.exe') -Force
Copy-Item (Join-Path $ReleaseBin 'cronqw.exe') -Destination (Join-Path $Stage 'cronqw.exe') -Force
Copy-Item (Join-Path $ReleaseBin 'WebView2Loader.dll') -Destination (Join-Path $Stage 'WebView2Loader.dll') -Force

$UiDest = Join-Path $Stage 'ui'
New-Item -ItemType Directory -Path $UiDest -Force | Out-Null
foreach ($asset in @('index.html', 'cronq.css', 'cronq.js')) {
    Copy-Item (Join-Path $UiSrc $asset) -Destination (Join-Path $UiDest $asset) -Force
}

New-Item -ItemType Directory -Path (Join-Path $Stage 'data') -Force | Out-Null
Set-Content -Path (Join-Path $Stage 'portable.flag') -Value 'portable' -Encoding ascii
Set-Content -Path (Join-Path $Stage 'HOW_TO_USE.txt') -Value @(
    "Cronq Open-Source Direct Edition (v$CronqVersion)",
    "==========================================",
    "- No Admin permission required",
    "- No Launcher, password, or activation key required",
    "- No Windows Service or Program Files installation",
    "",
    "How to use:",
    "1. Extract this folder anywhere (Downloads, Desktop, or USB).",
    "2. Double-click cronqw.exe to open the overlay directly.",
    "3. All settings, snaps, and cache stay inside .\data\ next to cronqw.exe.",
    "",
    "Shortcuts:",
    "- Alt+X / Shift+C / Mouse Side-Button: Show or hide overlay",
    "- Alt+C: Toggle transparent camouflage",
    "- Alt+G: Toggle click-through ghost mode",
    "- Alt+P: Take screenshot snap (saved in .\data\snaps\)",
    "- Alt+K: Lock hotkeys temporarily (Alt+K+X to unlock)",
    "- Close completely: run `cronq.exe kill` or close via Alt+Shift+K"
) -Encoding ascii

if (Test-Path $DirectDir) { Remove-Item -Recurse -Force $DirectDir }
Move-Item -Path $Stage -Destination $DirectDir

$DirectZip = Join-Path $WindowsDir 'cronq-direct-win64.zip'
if (Test-Path $DirectZip) { Remove-Item -Force $DirectZip }
Compress-Archive -Path (Join-Path $DirectDir '*') -DestinationPath $DirectZip -Force

$zipHash = (Get-FileHash $DirectZip -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "Direct standalone zip: $DirectZip ($zipHash)"
Get-ChildItem -Path $DirectDir
