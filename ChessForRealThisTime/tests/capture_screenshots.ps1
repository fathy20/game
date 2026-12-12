# Saves screenshots of the game window for the report and README.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File tests\capture_screenshots.ps1 -ExePath <exe> -OutDir <folder>
param(
    [string]$ExePath = '',
    [string]$OutDir = (Join-Path (Split-Path -Parent $PSScriptRoot) 'docs\screenshots')
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32 {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hWnd, ref POINT p);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
'@
$scan = @{ 'ENTER' = 0x1C; 'ESC' = 0x01; 'DOWN' = 0x50; 'UP' = 0x48; 'SPACE' = 0x39; 'LEFT' = 0x4B; 'M' = 0x32 }
$extended = @{ 'DOWN' = $true; 'UP' = $true; 'LEFT' = $true }

$exe = if ($ExePath) { $ExePath } else { Join-Path (Split-Path -Parent $PSScriptRoot) 'x64\Debug\ChessForRealThisTime.exe' }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$proc = Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -PassThru
$hwnd = [IntPtr]::Zero
for ($i = 0; $i -lt 100 -and $hwnd -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $proc.Refresh(); $hwnd = $proc.MainWindowHandle }
Start-Sleep -Milliseconds 1500
$origin = New-Object Win32+POINT
[void][Win32]::ClientToScreen($hwnd, [ref]$origin)

function Focus { [void][Win32]::SetForegroundWindow($hwnd); Start-Sleep -Milliseconds 150 }
function Press($name, $hold = 60) {
    Focus
    $flags = [uint32]($(if ($extended[$name]) { 1 } else { 0 }) -bor 8)
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds $hold
    [Win32]::keybd_event(0, [byte]$scan[$name], $flags -bor 2, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 250
}
function Shot($name) {
    Focus
    $bmp = New-Object System.Drawing.Bitmap 1200, 800
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($origin.X, $origin.Y, 0, 0, $bmp.Size)
    $g.Dispose()
    $path = Join-Path $OutDir "$name.png"
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host "saved $path"
}
try {
    Start-Sleep -Milliseconds 800
    Shot '01-main-menu'
    Press 'ENTER' ; Start-Sleep -Milliseconds 2500
    Shot '02-single-player-hud'
    Press 'ESC'; Start-Sleep -Milliseconds 500
    Shot '03-pause'
    Press 'ESC'            # resume
    Press 'ESC'; Press 'M'  # pause, then main menu
    Start-Sleep -Milliseconds 400
    # Main menu order: Single Player, Multiplayer, How to Play, About, Settings, Exit
    Press 'DOWN'; Press 'DOWN'; Press 'ENTER'; Start-Sleep -Milliseconds 500
    Shot '04-how-to-play'
    Press 'ESC'
    Press 'DOWN'; Press 'ENTER'; Start-Sleep -Milliseconds 500
    Shot '05-about'
    Press 'ESC'
} finally {
    if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
}
