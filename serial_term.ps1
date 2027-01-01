# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima
#
# A minimal serial terminal for the USB serial port of the Pico 2 (Windows PowerShell),
# for when no terminal program such as Tera Term is installed.
#
# Usage (in this folder):
#   powershell -ExecutionPolicy Bypass -File .\serial_term.ps1 -Port COM6
#
# Characters you type are sent to the Pico 2 as they are; Enter sends CR; Ctrl+C quits.
# Everything received is also saved in the logs folder (the file name is the port, date and
# time; the folder is not tracked by git). Use -NoLog to save nothing.
#
# On Linux and macOS use a terminal program instead, for example:
#   screen /dev/ttyACM0        (Linux)
#   screen /dev/cu.usbmodem*   (macOS)

param(
    [string]$Port = 'COM6',
    [switch]$NoLog
)

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200
$sp.DtrEnable = $true # the Pico 2 takes DTR as "a terminal is connected"
$sp.RtsEnable = $true
$sp.Encoding = [System.Text.Encoding]::UTF8
try {
    $sp.Open()
} catch {
    Write-Host "Cannot open $Port. Is another program (Tera Term, Serial Monitor) using it?" -ForegroundColor Red
    Write-Host "Ports now: $([System.IO.Ports.SerialPort]::GetPortNames() -join ', ')"
    exit 1
}

$log = $null
if (-not $NoLog) {
    $dir = Join-Path $PSScriptRoot 'logs'
    New-Item -ItemType Directory -Force $dir | Out-Null
    $path = Join-Path $dir ("{0}_{1}.log" -f $Port, (Get-Date -Format 'yyyyMMdd_HHmmss'))
    $log = New-Object System.IO.StreamWriter($path, $false, (New-Object System.Text.UTF8Encoding($false)))
    $log.AutoFlush = $true
}

Write-Host "Connected to $Port. Type here and press Enter. Ctrl+C to quit." -ForegroundColor Cyan
if ($log) { Write-Host "Saving to $path" -ForegroundColor Cyan }

try {
    while ($true) {
        if ($sp.BytesToRead -gt 0) {
            $text = $sp.ReadExisting()
            [Console]::Write($text)
            if ($log) { $log.Write($text) }
        }
        while ([Console]::KeyAvailable) {
            $k = [Console]::ReadKey($true)
            if ($k.Key -eq 'Enter') { $sp.Write("`r") }
            elseif ($k.Key -eq 'Backspace') { $sp.Write([string][char]8) }
            elseif ($k.KeyChar -ne [char]0) { $sp.Write([string]$k.KeyChar) }
        }
        Start-Sleep -Milliseconds 20
    }
} catch {
    Write-Host "`nDisconnected: $($_.Exception.Message)" -ForegroundColor Yellow
} finally {
    if ($sp.IsOpen) { $sp.Close() }
    if ($log) { $log.Close() }
}
