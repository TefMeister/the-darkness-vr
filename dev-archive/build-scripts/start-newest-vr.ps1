# start-newest-vr.ps1 -- The Darkness VR, the NEWEST build, in the headset with motion-controlled hands (2026-11-07, Tefa: "yes please
# keep updating the desktop icon for the newer ones"). The Desktop shortcut "The Darkness VR" runs this copy in C:\NonSteam\the-darkness\.
# It picks the build-home-xr-bNNN folder with the highest number that holds dk_vr_headset_hands.ps1 and runs that, so a new build
# folder is picked up with no change to the shortcut. Falls back to build-home-xr.
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$best = Get-ChildItem -Path $root -Directory -Filter "build-home-xr-b*" |
    Where-Object { $_.Name -match '^build-home-xr-b(\d+)$' -and (Test-Path (Join-Path $_.FullName "dk_vr_headset_hands.ps1")) } |
    Sort-Object { [int]($_.Name -replace '^build-home-xr-b', '') } -Descending | Select-Object -First 1
$dir = if ($best) { $best.FullName } else { Join-Path $root "build-home-xr" }
Write-Host "The Darkness VR: starting $(Split-Path -Leaf $dir)"
& (Join-Path $dir "dk_vr_headset_hands.ps1")
# 2027-01-01 (F-758; Tefa: "yes of course"): while the game is up the processor's fast cores are limited to 4,800 MHz, which takes
# about 27 W and 11 degrees off for under 2 % of the frame rate; dk_cool.ps1 (beside this file) waits for the game to end and puts
# Windows' setting back exactly as it was. No dk_cool.ps1 here = nothing is limited.
$cool = Join-Path $root "dk_cool.ps1"
$game = Get-Process -Name darknessrecomp -ErrorAction SilentlyContinue | Sort-Object StartTime -Descending | Select-Object -First 1
if ($game -and (Test-Path $cool)) {
    Start-Process powershell -WindowStyle Hidden -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-WindowStyle', 'Hidden', '-File', "`"$cool`"", '-ProcessId', $game.Id
    Write-Host "The Darkness VR: the fast cores are limited to 4800 MHz until the game closes"
}
Start-Sleep -Seconds 3
