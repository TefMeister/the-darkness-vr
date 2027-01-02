# start-newest-vr.ps1 -- The Darkness VR, the NEWEST build, in the headset with motion-controlled hands (2026-11-07, Tefa: "yes please
# keep updating the desktop icon for the newer ones"). The Desktop shortcut "The Darkness VR" runs this copy in C:\NonSteam\the-darkness\.
# It picks the build-home-xr-bNNN folder with the highest number that holds dk_vr_headset_hands.ps1 and runs that, so a new build
# folder is picked up with no change to the shortcut. Falls back to build-home-xr.
#
# 2027-01-02 (F-843, Tefa: "10 yes, but if ofxr works with it then i difinitely want to try it"): the frame-generation add-on OFXR-Bridge
# hooks into every VR game while its tray program runs, and then this game draws only half the pictures. So:
#   no switch          the add-on is kept out of this game (its own off switch, set for this game's process only)
#   -FrameGeneration   the add-on works in this game; its tray program is started when it is not running (DRK-123, a try-out)
param([switch]$FrameGeneration)
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$best = Get-ChildItem -Path $root -Directory -Filter "build-home-xr-b*" |
    Where-Object { $_.Name -match '^build-home-xr-b(\d+)$' -and (Test-Path (Join-Path $_.FullName "dk_vr_headset_hands.ps1")) } |
    Sort-Object { [int]($_.Name -replace '^build-home-xr-b', '') } -Descending | Select-Object -First 1
$dir = if ($best) { $best.FullName } else { Join-Path $root "build-home-xr" }
Write-Host "The Darkness VR: starting $(Split-Path -Leaf $dir)"
if ($FrameGeneration) {
    Remove-Item Env:XRFG_DISABLE_OFXR_BRIDGE -ErrorAction SilentlyContinue
    $state = Join-Path $env:LOCALAPPDATA "ofxr-bridge\status.json"
    $tray = "D:\SH2 builds\tools-holding\ofxr\unpacked\OFXRBridgeTray.exe"
    $running = Get-Process -Name OFXRBridgeTray -ErrorAction SilentlyContinue
    if (-not $running -and (Test-Path $tray)) {
        Start-Process -FilePath $tray -WorkingDirectory (Split-Path -Parent $tray)
        Start-Sleep -Seconds 4          # it arms itself within a second or two
    }
    $armed = (Test-Path $state) -and (Get-Content -Raw $state | ConvertFrom-Json).armed
    Write-Host "The Darkness VR: frame generation (OFXR-Bridge) is $(if ($armed) { 'ON' } else { 'NOT ready, the game starts without it' })"
} else {
    $env:XRFG_DISABLE_OFXR_BRIDGE = "1"
}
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
