@echo off
rem ===========================================================================
rem  Smart City Emergency Response System - build script
rem  Configures (first run only) and compiles the C++ backend and tests with
rem  CMake + Ninja + MinGW-w64 GCC. Output: build\bin\ercs_server.exe
rem ===========================================================================
setlocal EnableExtensions
cd /d "%~dp0"

call :find_tools
if errorlevel 1 exit /b 1

if not exist "build\build.ninja" (
    echo [build] Configuring project with CMake ^(Ninja, Release^)...
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
    if errorlevel 1 goto :fail
)

echo [build] Compiling...
cmake --build build
if errorlevel 1 goto :fail

echo.
echo [build] Build succeeded:
echo         build\bin\ercs_server.exe   ^(application server^)
echo         build\bin\ercs_tests.exe    ^(test suite^)
exit /b 0

:fail
echo.
echo [build] BUILD FAILED. See the messages above.
exit /b 1

rem ---------------------------------------------------------------------------
rem  Locate g++, cmake and ninja. Uses PATH first, then common install folders
rem  (WinLibs via winget, MSYS2 UCRT64, C:\mingw64, Kitware CMake).
rem ---------------------------------------------------------------------------
:find_tools
where g++ >nul 2>nul
if errorlevel 1 (
    for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*") do (
        if exist "%%~D\mingw64\bin\g++.exe" set "PATH=%%~D\mingw64\bin;%PATH%"
    )
)
where g++ >nul 2>nul
if errorlevel 1 if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where g++ >nul 2>nul
if errorlevel 1 if exist "C:\mingw64\bin\g++.exe" set "PATH=C:\mingw64\bin;%PATH%"
where cmake >nul 2>nul
if errorlevel 1 if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "PATH=%ProgramFiles%\CMake\bin;%PATH%"
where ninja >nul 2>nul
if errorlevel 1 (
    for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja*") do (
        if exist "%%~D\ninja.exe" set "PATH=%%~D;%PATH%"
    )
)

set "MISSING="
where g++ >nul 2>nul || set "MISSING=%MISSING% g++"
where cmake >nul 2>nul || set "MISSING=%MISSING% cmake"
where ninja >nul 2>nul || set "MISSING=%MISSING% ninja"
if defined MISSING (
    echo [build] Required tools not found:%MISSING%
    echo [build] Install them, for example with:
    echo           winget install BrechtSanders.WinLibs.POSIX.UCRT
    echo         ^(WinLibs includes GCC, CMake and Ninja^), then run build.bat again.
    exit /b 1
)
exit /b 0
