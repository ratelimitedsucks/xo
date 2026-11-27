@echo off
rem Builds XO.exe and xo_tests.exe (Release, static, single files). Usage: build.bat [test]
setlocal
call "%~dp0tools\vcenv.cmd" || exit /b 1
cd /d "%~dp0"
if not exist build\build.ninja (
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl || exit /b 1
)
cmake --build build || exit /b 1
if not exist dist mkdir dist
copy /y build\XO.exe dist\XO.exe >nul || exit /b 1
copy /y build\xo-cli.exe dist\xo-cli.exe >nul || exit /b 1
echo BUILD_OK dist\XO.exe dist\xo-cli.exe
if /i "%1"=="test" (
  build\xo_tests.exe || exit /b 1
)
