@echo off
setlocal
rem Home-PC build of the ReXGlue SDK (2026-09-27). Checkout: rexglue-sdk v0.10.0 release (c94f5eb) with
rem submodules; then fixlinks (symlinks arrive as text on Windows), then these patches, line endings
rem LF: condemned-2-vr 01, and this repo's sdk-patches 04, 05, 06, 07, 08, 08b, 08c (08s added 2026-10-24), then condemned-2-vr 09 and 09b (OpenXR per eye, the headset's tangents; added 2026-10-25), then this repo's 10 and 11 (hands, pad buttons) and 12 (the two repeating GPU errors logged the first 20 times, then one line per 10,000; added 2026-11-05) and 13 (headset brightness dial DK_XR_GAMMA, per-eye brightness log, quit without DLL clean-up; added 2026-11-06), then 14-16, then 17 (the left thumb rest as bit 0x0400, Touch only, with a fallback; added 2026-11-14), then 18 (every draw asks the game dk_draw_ndc for its screen scale and offset: the HUD panel; added 2026-11-30), then 19 (the game's own picture hung in the room as a quad layer, rex_xr_overlay: the wheels; a folder with two new files and apply.py; added 2026-12-01), then 20 (DK_PS_LOG, a log of the pixel shaders) and 21 (the game's colour table read without its border; added 2026-12-24), then 22 (uploads moved in front of the draws, off unless DK_HOIST_UPLOADS=1; added 2026-12-25) and 23 (the pass ledger, off unless DK_PASS_LEDGER is set; added 2026-12-26). Condemned-2-vr 02 is NOT applied:
rem on the v0.10.0 release it breaks configure (imgui "not in any export set"); the game build passes the
rem third-party include folders instead.
set ROOT=D:\the-darkness-build
set LOGDIR=%ROOT%\logs
if not exist "%LOGDIR%" mkdir "%LOGDIR%"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" > "%LOGDIR%\vcvars.log" 2>&1
if errorlevel 1 ( echo VCVARS FAILED & exit /b 1 )
rem LLVM's own clang first: an llvm-mingw clang may also be on PATH and targets the wrong ABI.
set "PATH=C:\Program Files\LLVM\bin;C:\Program Files\CMake\bin;%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe;%PATH%"
cd /d %ROOT%\rexglue-sdk
if exist out\build\win-amd64\build.ninja goto configured
echo ### CONFIGURE
cmake --preset win-amd64 -DCMAKE_C_COMPILER_TARGET=x86_64-pc-windows-msvc -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc > "%LOGDIR%\sdk-cfg.txt" 2>&1
if errorlevel 1 ( echo CONFIGURE FAILED & exit /b 1 )
:configured
rem 2026-11-10: a compiler update leaves stale precompiled headers that fail every file; cleared here when it changed.
call "%~dp0home_stale_pch.bat" out\build\win-amd64
echo ### BUILD Release
cmake --build out\build\win-amd64 --config Release > "%LOGDIR%\sdk-build.txt" 2>&1
echo build errorlevel: %errorlevel%
echo ### FINISHED
