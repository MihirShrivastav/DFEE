# Builds Film Lab (Release) and stages a clean, self-contained deploy folder at
# desktop\out\dist\FilmLab, then zips it to desktop\out\dist\FilmLab-portable.zip.
#
# Run from anywhere:  powershell -ExecutionPolicy Bypass -File desktop\packaging\deploy.ps1
# Then (optional installer):  ISCC.exe desktop\packaging\FilmLab.iss
#
# Prereqs: the Qt MSVC kit (for windeployqt), Visual Studio 2022 (for the VC++ runtime
# DLLs) and a configured CMake build at desktop\out\build.

param(
    [string]$Qt = "C:\Qt\6.8.3\msvc2022_64",
    [string]$Config = "Release"
)
$ErrorActionPreference = "Stop"

$repo  = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$build = Join-Path $repo "desktop\out\build"
$dist  = Join-Path $repo "desktop\out\dist\FilmLab"
$exe   = Join-Path $dist "FilmLab.exe"

Write-Host "Building DFEE ($Config)..."
cmake --build $build --config $Config --target DFEE

Write-Host "Staging clean deploy folder: $dist"
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force $dist | Out-Null

Copy-Item (Join-Path $build "$Config\DFEE.exe") $exe

Write-Host "Running windeployqt (Qt runtime + QML)..."
& (Join-Path $Qt "bin\windeployqt.exe") --release --qmldir (Join-Path $repo "desktop\qml") --no-translations $exe | Out-Null

# The edit store uses SQLite only. The other SQL drivers need client libraries (libpq,
# Mimer, ODBC) that are not shipped, so leave them out.
Get-ChildItem (Join-Path $dist "sqldrivers") -Filter "*.dll" | Where-Object { $_.Name -ne "qsqlite.dll" } | Remove-Item -Force

Write-Host "Copying engine (non-Qt) DLLs..."
Copy-Item (Join-Path $build "$Config\*.dll") $dist -Force

Write-Host "Copying the Visual C++ runtime (app-local)..."
# A clean PC may not have the VC++ 2015-2022 redistributable; Microsoft permits app-local
# deployment of these DLLs. The UCRT ships with Windows 10 and later.
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
$redist = Get-ChildItem (Join-Path $vs "VC\Redist\MSVC") -Directory |
    Where-Object { $_.Name -match '^\d+\.' } | Sort-Object { [version]$_.Name } | Select-Object -Last 1
if (-not $redist) { throw "Visual C++ redistributable folder not found under $vs" }
$crt = Get-ChildItem (Join-Path $redist.FullName "x64") -Directory -Filter "Microsoft.VC*.CRT" | Select-Object -First 1
$omp = Get-ChildItem (Join-Path $redist.FullName "x64") -Directory -Filter "Microsoft.VC*.OpenMP" | Select-Object -First 1
if (-not $crt -or -not $omp) { throw "Visual C++ CRT/OpenMP runtime folders not found in $($redist.FullName)" }
Copy-Item (Join-Path $crt.FullName "*.dll") $dist -Force
Copy-Item (Join-Path $omp.FullName "*.dll") $dist -Force

Write-Host "Bundling film stock profiles..."
Copy-Item (Join-Path $repo "profiles") (Join-Path $dist "profiles") -Recurse -Force

$licenses = Join-Path $dist "licenses"
New-Item -ItemType Directory -Force $licenses | Out-Null
Copy-Item (Join-Path $repo "cpp_engine\out\build\windows-msvc-vcpkg\vcpkg_installed\x64-windows\share\libraw\copyright") (Join-Path $licenses "libraw.txt")

$zip = Join-Path $repo "desktop\out\dist\FilmLab-portable.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Write-Host "Zipping portable build: $zip"
Compress-Archive -Path $dist -DestinationPath $zip

Write-Host "Done. Portable folder: $dist"
Write-Host "Portable zip:          $zip"
Write-Host "Installer (optional):  ISCC.exe $($PSScriptRoot)\FilmLab.iss"
