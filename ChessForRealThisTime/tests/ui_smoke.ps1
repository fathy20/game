# Drives the real game window with keyboard input and checks what the screen shows.
# Keys are sent as hardware scan codes (keybd_event), so the result does not depend on
# the keyboard layout (SendKeys fails for letters such as M on an Arabic layout).
# Screens are compared by pixel samples: menu, playing (moving), paused (frozen), back to menu.
# Needs the built game (x64\Debug\ChessForRealThisTime.exe) and an interactive desktop session.
# Usage:  powershell -ExecutionPolicy Bypass -File tests\ui_smoke.ps1

param(
    # Which exe to test (default: the Debug build). Use the Release exe to test the package.
    [string]$ExePath = '',
    # Folder the game is started in. Any folder works; the default is a folder that is not the exe folder.
    [string]$WorkingDir = $env:TEMP
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Win32 {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@

$project = Split-Path -Parent $PSScriptRoot
$solution = Split-Path -Parent $project
$exe = if ($ExePath) { $ExePath } else { Join-Path $solution 'x64\Debug\ChessForRealThisTime.exe' }
if (-not (Test-Path $exe)) { throw "Game not built: $exe" }

# Set 1 scan codes. Extended keys (arrows) need the 0xE0 flag.
$keys = @{
    'ENTER' = @(0x1C, $false); 'ESC' = @(0x01, $false); 'M' = @(0x32, $false);
    'DOWN'  = @(0x50, $true);  'UP'  = @(0x48, $true)
}

$results = [ordered]@{}

function Get-WindowHash($hwnd) {
    $r = New-Object Win32+RECT
    [void][Win32]::GetWindowRect($hwnd, [ref]$r)
    $w = $r.R - $r.L; $h = $r.B - $r.T
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
    $sb = New-Object System.Text.StringBuilder
    for ($y = 0; $y -lt $h; $y += 20) {
        for ($x = 0; $x -lt $w; $x += 20) { [void]$sb.Append($bmp.GetPixel($x, $y).ToArgb()).Append(',') }
    }
    $g.Dispose(); $bmp.Dispose()
    $md5 = [System.Security.Cryptography.MD5]::Create()
    return ([BitConverter]::ToString($md5.ComputeHash([Text.Encoding]::ASCII.GetBytes($sb.ToString())))) -replace '-', ''
}

function Send($name, $pauseMs = 700) {
    [void][Win32]::SetForegroundWindow($script:hwnd)
    Start-Sleep -Milliseconds 150
    $scan, $ext = $keys[$name]
    # 8 = KEYEVENTF_SCANCODE (use the scan code, not the virtual key); 1 = KEYEVENTF_EXTENDEDKEY
    $flags = [uint32]($(if ($ext) { 1 } else { 0 }) -bor 8)
    [Win32]::keybd_event(0, [byte]$scan, $flags, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 60
    [Win32]::keybd_event(0, [byte]$scan, $flags -bor 2, [UIntPtr]::Zero)   # 2 = KEYUP
    Start-Sleep -Milliseconds $pauseMs
}

$proc = Start-Process -FilePath $exe -WorkingDirectory $WorkingDir -PassThru
$script:hwnd = [IntPtr]::Zero
for ($i = 0; $i -lt 100 -and $script:hwnd -eq [IntPtr]::Zero; $i++) {
    Start-Sleep -Milliseconds 100
    $proc.Refresh()
    $script:hwnd = $proc.MainWindowHandle
}
if ($script:hwnd -eq [IntPtr]::Zero) { Stop-Process -Id $proc.Id -Force; throw 'Game window did not appear.' }
Start-Sleep -Milliseconds 1500

try {
    $menu1 = Get-WindowHash $script:hwnd
    Send 'ENTER' 1500                         # Start Game
    $play1 = Get-WindowHash $script:hwnd
    Start-Sleep -Milliseconds 400
    $play2 = Get-WindowHash $script:hwnd
    $results['Menu: Enter starts the game (screen changes)'] = ($menu1 -ne $play1)
    $results['Playing: screen keeps changing (moving objects)'] = ($play1 -ne $play2)

    Send 'ESC' 800                            # pause
    $pause1 = Get-WindowHash $script:hwnd
    Start-Sleep -Milliseconds 800
    $pause2 = Get-WindowHash $script:hwnd
    $results['Pause: Esc shows pause screen'] = ($pause1 -ne $play2)
    $results['Pause: screen frozen while paused'] = ($pause1 -eq $pause2)

    Send 'ESC' 800                            # resume
    $resumed = Get-WindowHash $script:hwnd
    Start-Sleep -Milliseconds 400
    $resumed2 = Get-WindowHash $script:hwnd
    $results['Resume: Esc resumes (screen moving again)'] = ($resumed -ne $resumed2)

    Send 'ESC' 800                            # pause again
    Send 'M' 800                              # main menu
    $menu2 = Get-WindowHash $script:hwnd
    $results['Pause: M returns to main menu (matches first menu)'] = ($menu2 -eq $menu1)

    for ($d = 0; $d -lt 5; $d++) { Send 'DOWN' 150 }   # Exit is the 6th menu item
    Send 'ENTER' 1500
    $proc.Refresh()
    $results['Menu: Exit item closes the game'] = $proc.HasExited
} finally {
    if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force; $results['Cleanup: game stopped by script'] = $true }
}

foreach ($k in $results.Keys) {
    $state = if ($results[$k]) { 'PASS' } else { 'FAIL' }
    "$state`t$k"
}
if ($results.Values -contains $false) { exit 1 } else { exit 0 }
