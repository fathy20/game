# Generates sounds\powerup.wav: a short rising three-note chime (22050 Hz, 16-bit mono).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\make_powerup_sound.ps1

$ErrorActionPreference = 'Stop'
$solution = Split-Path -Parent $PSScriptRoot
$out = Join-Path $solution 'ChessForRealThisTime\sounds\powerup.wav'

$rate = 22050
$notes = @(660.0, 880.0, 1320.0)   # Hz
$noteSeconds = 0.09
$samples = New-Object System.Collections.Generic.List[int16]
foreach ($f in $notes) {
    $n = [int]($rate * $noteSeconds)
    for ($i = 0; $i -lt $n; $i++) {
        $t = $i / $rate
        $env = [Math]::Exp(-6.0 * $t / $noteSeconds)           # quick decay
        $v = [Math]::Sin(2 * [Math]::PI * $f * $t) * $env * 0.45
        $samples.Add([int16]([Math]::Round($v * 32767)))
    }
}

$dataBytes = $samples.Count * 2
$fs = [IO.File]::Open($out, 'Create')
$bw = New-Object IO.BinaryWriter($fs)
$bw.Write([Text.Encoding]::ASCII.GetBytes('RIFF')); $bw.Write([int](36 + $dataBytes))
$bw.Write([Text.Encoding]::ASCII.GetBytes('WAVE'))
$bw.Write([Text.Encoding]::ASCII.GetBytes('fmt ')); $bw.Write([int]16)
$bw.Write([int16]1); $bw.Write([int16]1); $bw.Write([int]$rate); $bw.Write([int]($rate * 2))
$bw.Write([int16]2); $bw.Write([int16]16)
$bw.Write([Text.Encoding]::ASCII.GetBytes('data')); $bw.Write([int]$dataBytes)
foreach ($s in $samples) { $bw.Write($s) }
$bw.Close(); $fs.Close()
Write-Host "Wrote $out ($dataBytes data bytes)"
