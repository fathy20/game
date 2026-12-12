# Builds and runs the Asteroids logic tests (tests/GameTests.cpp).
# Needs Visual Studio 2022/2026 with the C++ workload and the SFML 3 debug files
# already used by the project (lib\ and include\ in the solution folder, DLLs in x64\Debug).
# Usage (from anywhere):  powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1

$ErrorActionPreference = 'Stop'

$project  = Split-Path -Parent $PSScriptRoot                 # ChessForRealThisTime
$solution = Split-Path -Parent $project                      # solution folder (lib, include, x64)
$vcvars   = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) {
    $vcvars = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio' -Recurse -Filter vcvars64.bat -ErrorAction SilentlyContinue |
              Select-Object -First 1 -ExpandProperty FullName
}
if (-not $vcvars) { throw 'vcvars64.bat not found. Install the Visual Studio C++ tools.' }

$out = Join-Path $project 'tests\out'
New-Item -ItemType Directory -Force $out | Out-Null

$build = "call `"$vcvars`" >nul && cd /d `"$project`" && " +
         "cl /nologo /EHsc /std:c++17 /MDd /D_DEBUG /Zi /I`"$solution\include`" /I. " +
         "/Fe:tests\out\GameTests.exe /Fo:tests\out\ /Fd:tests\out\ " +
         "tests\GameTests.cpp Game.cpp Network.cpp " +
         "/link /LIBPATH:`"$solution\lib`" sfml-graphics-d.lib sfml-window-d.lib sfml-system-d.lib sfml-audio-d.lib sfml-network-d.lib user32.lib"

cmd /c $build
if ($LASTEXITCODE -ne 0) { throw "Build failed (exit $LASTEXITCODE)." }

# The test exe loads the SFML DLLs from sfml-bin (run tools\get_sfml.ps1 once).
$env:PATH = "$solution\sfml-bin;$env:PATH"
Push-Location $project
try {
    & "$out\GameTests.exe" | Tee-Object -FilePath (Join-Path $out 'results.txt')
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}
exit $code
