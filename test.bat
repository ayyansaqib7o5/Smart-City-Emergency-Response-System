@echo off
rem ===========================================================================
rem  Smart City Emergency Response System - build and run the test suite
rem  Usage: test.bat [filter]     e.g. test.bat dsa   or   test.bat api
rem ===========================================================================
setlocal EnableExtensions
cd /d "%~dp0"

call "%~dp0build.bat"
if errorlevel 1 (
    echo [test] Cannot run tests: the build failed.
    exit /b 1
)

echo.
echo [test] Running tests...
echo.
"build\bin\ercs_tests.exe" %*
set "CODE=%ERRORLEVEL%"
echo.
if "%CODE%"=="0" (echo [test] All tests passed.) else (echo [test] Some tests FAILED ^(exit code %CODE%^).)
exit /b %CODE%
