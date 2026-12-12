# Builds the Release x64 exe and packages a portable, submission-ready ZIP.
# The ZIP contains the exe, the SFML 3.0.2 runtime DLLs, the Visual C++ runtime DLLs
# (so no Visual Studio or redistributable install is needed), images, sounds, README,
# controls and the project documents.
#
# Needs: Visual Studio C++ tools (for MSBuild and the VC runtime files) and sfml-bin\
# (run tools\get_sfml.ps1 once).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\package.ps1

$ErrorActionPreference = 'Stop'
$solution = Split-Path -Parent $PSScriptRoot
$project = Join-Path $solution 'ChessForRealThisTime'
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
$crtDir = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Redist\MSVC\14.44.35112\x64\Microsoft.VC143.CRT'

foreach ($p in @($msbuild, $crtDir, (Join-Path $solution 'sfml-bin'))) {
    if (-not (Test-Path $p)) { throw "Missing: $p" }
}

# 1. Release build.
& $msbuild (Join-Path $solution 'ChessForRealThisTime.sln') /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Release build failed ($LASTEXITCODE)." }

$releaseDir = Join-Path $solution 'x64\Release'
$stageRoot = Join-Path $solution 'release'
$stage = Join-Path $stageRoot 'Asteroids'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

# 2. Game files.
Copy-Item (Join-Path $releaseDir 'ChessForRealThisTime.exe') $stage
Copy-Item (Join-Path $project 'images') (Join-Path $stage 'images') -Recurse
Copy-Item (Join-Path $project 'sounds') (Join-Path $stage 'sounds') -Recurse

# 3. Runtime DLLs: release SFML only (the -d- debug DLLs are not needed), plus the VC runtime.
Get-ChildItem (Join-Path $solution 'sfml-bin') -Filter 'sfml-*-3.dll' |
    Where-Object { $_.Name -notmatch '-d-3\.dll$' } | Copy-Item -Destination $stage
foreach ($dll in 'MSVCP140.dll', 'VCRUNTIME140.dll', 'VCRUNTIME140_1.dll') {
    Copy-Item (Join-Path $crtDir $dll) $stage
}

# 4. Documents.
Copy-Item (Join-Path $solution 'README.md') $stage
New-Item -ItemType Directory -Force (Join-Path $stage 'docs') | Out-Null
Get-ChildItem (Join-Path $solution 'docs') -File | Where-Object { $_.Extension -in '.md', '.docx' } |
    Copy-Item -Destination (Join-Path $stage 'docs')
foreach ($folder in 'screenshots', 'diagrams') {
    $src = Join-Path $solution "docs\$folder"
    if (Test-Path $src) { Copy-Item $src (Join-Path $stage "docs\$folder") -Recurse }
}
Copy-Item (Join-Path $solution 'docs\LICENSES') (Join-Path $stage 'LICENSES') -Recurse
# Remove intermediate Mermaid sources from the package; the PNG diagrams stay.
Get-ChildItem (Join-Path $stage 'docs\diagrams') -Filter '*.mmd' -ErrorAction SilentlyContinue | Remove-Item -Force

Set-Content -Path (Join-Path $stage 'THIRD_PARTY.txt') -Encoding ASCII -Value @'
Third-party runtime files in this package

SFML 3.0.2 (sfml-*-3.dll)
  Simple and Fast Multimedia Library, zlib/libpng license.
  https://www.sfml-dev.org/license.php

Microsoft Visual C++ runtime (MSVCP140.dll, VCRUNTIME140.dll, VCRUNTIME140_1.dll)
  Redistributed under the Visual Studio redistributable terms.
  Needed on computers without the Visual C++ 2015-2022 redistributable.

Fonts: the game uses the system font C:\Windows\Fonts\arial.ttf (no font file is bundled).
'@

# 5. Verify the package before zipping: every DLL the exe imports must be present.
$needed = 'sfml-graphics-3.dll', 'sfml-window-3.dll', 'sfml-system-3.dll', 'sfml-audio-3.dll',
          'MSVCP140.dll', 'VCRUNTIME140.dll', 'VCRUNTIME140_1.dll'
$missing = $needed | Where-Object { -not (Test-Path (Join-Path $stage $_)) }
if ($missing) { throw "Package is missing: $($missing -join ', ')" }
if (Get-ChildItem $stage -Filter '*-d-3.dll') { throw 'Debug SFML DLL found in the release package.' }

# 6. ZIP.
$zip = Join-Path $stageRoot 'Asteroids-FinalProject-Release-x64.zip'
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path $stage -DestinationPath $zip
$size = [math]::Round((Get-Item $zip).Length / 1MB, 2)
Write-Host "Package: $zip ($size MB)"
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
"$hash  $(Split-Path $zip -Leaf)" | Set-Content -Path "$zip.sha256" -Encoding ASCII
Write-Host "SHA-256: $hash"
