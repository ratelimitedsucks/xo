@echo off
rem Builds into build-alt\ (used for iterating while another build may be running in build\).
call "%~dp0vcenv.cmd" || exit /b 1
cd /d "%~dp0.."
if not exist build-alt\build.ninja (
  cmake -S . -B build-alt -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl >nul || exit /b 1
)
cmake --build build-alt || exit /b 1
echo BUILD_OK build-alt
