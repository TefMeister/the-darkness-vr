@echo off
setlocal
rem The SDK build for when another game is running on this PC (2026-12-26): the same build as
rem home_build_sdk.bat, but at low priority and with 6 compile jobs, so a game in the headset keeps
rem its frame rate. The tree must already be configured (home_build_sdk.bat does that the first time).
set ROOT=D:\the-darkness-build
set LOGDIR=%ROOT%\logs
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" > "%LOGDIR%\vcvars.log" 2>&1
if errorlevel 1 ( echo VCVARS FAILED & exit /b 1 )
set "PATH=C:\Program Files\LLVM\bin;C:\Program Files\CMake\bin;%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe;%PATH%"
cd /d %ROOT%\rexglue-sdk
if not exist out\build\win-amd64\build.ninja ( echo NOT CONFIGURED: run home_build_sdk.bat once & exit /b 1 )
call "%~dp0home_stale_pch.bat" out\build\win-amd64
echo ### BUILD Release (low priority, 6 jobs)
start "" /low /b /wait cmake --build out\build\win-amd64 --config Release -- -j 6 > "%LOGDIR%\sdk-build.txt" 2>&1
echo build errorlevel: %errorlevel%
echo ### FINISHED
