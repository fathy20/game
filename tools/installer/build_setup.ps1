# Builds release\standalone\Asteroids-Setup.exe with the built-in Windows IExpress tool.
# The setup copies Asteroids.exe and the Visual C++ runtime DLLs to %LOCALAPPDATA%\Programs\Asteroids,
# and adds Desktop and Start Menu shortcuts and an uninstaller entry.
# Needs: release\standalone\Asteroids.exe and the MSVCP140/VCRUNTIME140 DLLs (see tools\package_standalone.ps1).
$ErrorActionPreference = 'Stop'
$solution = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$standalone = Join-Path $solution 'release\standalone'
$stage = Join-Path $env:TEMP 'asteroids-setup-stage'
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item (Join-Path $standalone 'Asteroids.exe') $stage
Copy-Item (Join-Path $standalone '*.dll') $stage
Copy-Item (Join-Path $PSScriptRoot 'install.ps1') $stage
Copy-Item (Join-Path $PSScriptRoot 'uninstall.ps1') $stage
Copy-Item (Join-Path $solution 'README.md') $stage

$files = @(Get-ChildItem $stage -File | Select-Object -ExpandProperty Name)
$target = Join-Path $standalone 'Asteroids-Setup.exe'
$fileStrings = @(); $fileList = @(); $i = 0
foreach ($f in $files) { $fileStrings += ('FILE{0}="{1}"' -f $i, $f); $fileList += ('%FILE{0}%=' -f $i); $i++ }

$sed = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=0
HideExtractAnimation=1
UseLongFileName=1
InsideCompressed=0
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=%InstallPrompt%
DisplayLicense=%DisplayLicense%
FinishMessage=%FinishMessage%
TargetName=%TargetName%
FriendlyName=%FriendlyName%
AppLaunched=%AppLaunched%
PostInstallCmd=%PostInstallCmd%
AdminQuietInstCmd=%AdminQuietInstCmd%
UserQuietInstCmd=%UserQuietInstCmd%
SourceFiles=SourceFiles
[Strings]
InstallPrompt=
DisplayLicense=
FinishMessage=ASTEROIDS is installed. Start it from the Desktop or Start Menu.
TargetName=$target
FriendlyName=ASTEROIDS Setup
AppLaunched=powershell.exe -NoProfile -ExecutionPolicy Bypass -File install.ps1
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
$($fileStrings -join "`r`n")
[SourceFiles]
SourceFiles0=$stage\
[SourceFiles0]
$($fileList -join "`r`n")
"@
$sedPath = Join-Path $stage 'setup.sed'
Set-Content -Path $sedPath -Value $sed -Encoding ASCII
Push-Location $stage
try { & iexpress.exe /N /Q $sedPath | Out-Null } finally { Pop-Location }
if (-not (Test-Path $target)) { throw 'IExpress did not create the setup file.' }
Write-Host "Created $target ($((Get-Item $target).Length) bytes) with: $($files -join ', ')"
