@echo off
rem Sets up MSVC x64 (VS 2026) with SDK 10.0.26100.0 (the 28000 SDK's mt.exe does not run on Windows 10), plus bundled CMake/Ninja.
set "VS=C:\Program Files\Microsoft Visual Studio\18\Community"
set "SDKVER="
if exist "%ProgramFiles(x86)%\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe" set "SDKVER=10.0.26100.0"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" %SDKVER% >nul 2>nul
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
