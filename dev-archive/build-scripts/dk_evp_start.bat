@echo off
rem dk_evp_start.bat -- ONE double click (2026-12-06, the Desktop icon "Darkness EVP test"): The Darkness on the OpenXR
rem Simulator (the pretend headset) in NY3_Mansion with the robot's hands, the pistol in the right hand, and Enhanced VR
rem Presence open on it. The same shape as Village's evp_start.bat (visceral-re8-vr dev-archive/rebuild2/tools/sim).
rem   1. VR Bench on for the test copy (the robot's hands reach the game only through it)
rem   2. the game into NY3_Mansion (dk_place.py --keep: the title, the menu, the level jump; about 1.5 minutes)
rem   3. the robot's hands (puppet.py run, PUPPET_CMD / PUPPET_EVP pointed at this copy) in a small window of its own,
rem      minimised: closing that window stops the hands. While FLY is on they stay where they were.
rem   4. the pistol into the right hand (the game bridge: holster.want 1), the head home, then the app
rem Refuses when the game is already running. To end: close the app, then close the game (dk_close.py) and
rem `vrbench.py stop`.
setlocal
set HERE=%~dp0
rem 2026-12-28: b120 = the installed b116 + the hand spheres, the body's widths and the Timings tab (was b098)
set TEST=C:\NonSteam\the-darkness\build-test-b120
set SIM=%USERPROFILE%\github-backups\visceral-re8-vr\dev-archive\rebuild2\tools\sim
set VB=%USERPROFILE%\github-backups\_lanes-next-wt\plugins\lanes\tools\vrbench\vrbench.py
tasklist /FI "IMAGENAME eq darknessrecomp.exe" | "%SystemRoot%\System32\find.exe" /I "darknessrecomp.exe" >nul && (echo The Darkness is already running: close it first. & pause & exit /b 1)
echo VR Bench on for the test copy...
python "%VB%" start "%TEST%\darknessrecomp.exe"
python -c "import os, json; p = os.path.expandvars(r'%%LOCALAPPDATA%%\OpenXR-Simulator\head_pose_command.json'); json.dump({'x': 0.0, 'y': 1.7, 'z': 0.0, 'yaw': 0.0, 'pitch': 0.0, 'roll': 0.0}, open(p, 'w'))"
echo Starting The Darkness into NY3_Mansion: about 1.5 minutes. Do not click into the game window while it loads...
python "%HERE%dk_place.py" "%TEST%" NY3_Mansion rtv "%TEMP%\dk-evp-start" --keep --at 3
set PUPPET_CMD=%TEST%\puppet_cmd.json
set PUPPET_EVP=%TEST%\reframework\data\grip_zones\evp.json
python "%SIM%\puppet.py" set wobble=0 stop=0 >nul
python "%SIM%\puppet.py" hold the-darkness >nul
start "Robot hands (close to stop them)" /min python "%SIM%\puppet.py" run
"%SystemRoot%\System32\timeout.exe" /t 2 /nobreak >nul
python "%HERE%dk_evp_gun.py" 1 40
rem 2026-12-22 (F-364): the first pistol drops out of the hand within a minute; asked again it stays
"%SystemRoot%\System32\timeout.exe" /t 20 /nobreak >nul
python "%HERE%dk_evp_gun.py" 1 40
start "" "%USERPROFILE%\github-backups\enhanced-vr-presence\dist\EnhancedVRPresence.exe" --game "%TEST%"
echo Done: press "Game left, app right" in Enhanced VR Presence.
"%SystemRoot%\System32\timeout.exe" /t 8 >nul
