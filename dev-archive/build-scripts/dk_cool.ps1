# dk_cool.ps1 -- the processor runs cooler while the game is up (F-758, 2027-01-01).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File dk_cool.ps1 -ProcessId <the game's id> [-Mhz 4800]
#
# Why: The Darkness keeps all six fast cores half busy at their top speed (5.2 GHz), and the top speed steps are the
# hot ones. Measured 2027-01-01 (pretend headset, one spot, two minutes each): no limit 91 W, hottest core 90 degrees on
# average and 95 at most; fast cores limited to 4800 MHz: 64 W, 79 on average, 85 at most; 68.8 against 67.6 eye pairs a
# second. Note modding-notes/2027-01-01e-f-758-....
#
# What it does: sets Windows' own "maximum processor frequency" for the fast cores (power setting PROCFREQMAX1) on the
# power plan in use, waits until the game's process has ended, and puts back exactly what was there before.
# If this script is ever cut off (a power cut, the PC switched off), the value from before is still in the small file
# it leaves beside the user's temporary files, and the next start puts it back first.
# Needs no administrator rights. -Mhz 0 = do nothing.
param([Parameter(Mandatory = $true)][int]$ProcessId, [int]$Mhz = 4800)

$Setting = '75b0ae3f-bce0-45a7-8c89-c9611c25e101'
$Keep = Join-Path $env:LOCALAPPDATA 'dk_cool_before.txt'

function Get-Limit {
  $line = powercfg /qh scheme_current sub_processor $Setting | Select-String 'Current AC Power Setting Index: 0x([0-9a-fA-F]+)'
  if (-not $line) { return $null }
  return [Convert]::ToInt32($line.Matches[0].Groups[1].Value, 16)
}

function Set-Limit([int]$value) {
  powercfg /setacvalueindex scheme_current sub_processor $Setting $value | Out-Null
  powercfg /setactive scheme_current | Out-Null
}

if ($Mhz -le 0) { exit 0 }
if (Test-Path $Keep) {   # left by a run that was cut off: put that back first
  $old = [int](Get-Content $Keep -TotalCount 1)
  Set-Limit $old
  Remove-Item $Keep -Force
}
$before = Get-Limit
if ($null -eq $before) { exit 1 }   # this PC has no such setting: leave everything alone
Set-Content -Path $Keep -Value $before -Encoding ascii
try {
  Set-Limit $Mhz
  $game = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
  if ($game) { $game.WaitForExit() }
}
finally {
  Set-Limit $before
  Remove-Item $Keep -Force -ErrorAction SilentlyContinue
}
