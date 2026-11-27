@echo off
rem Find the installed MSVC x64 toolchain and its bundled CMake and Ninja.
set "VS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath`) do set "VS=%%I"
if not defined VS (
  echo Visual Studio with the C++ desktop workload and CMake tools is required.
  exit /b 1
)
set "SDKVER="
rem Prefer the SDK whose manifest tool also runs on Windows 10.
if exist "%ProgramFiles(x86)%\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe" set "SDKVER=10.0.26100.0"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" %SDKVER% >nul || exit /b 1
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
