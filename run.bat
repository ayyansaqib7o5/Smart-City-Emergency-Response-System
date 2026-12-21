@echo off
rem ===========================================================================
rem  Smart City Emergency Response System - build and start the server
rem  Usage: run.bat [--port N] [--data-dir PATH] [--sample]
rem ===========================================================================
setlocal EnableExtensions
cd /d "%~dp0"

call "%~dp0build.bat"
if errorlevel 1 (
    echo [run] Cannot start: the build failed.
    pause
    exit /b 1
)

set "PORT=8080"
:parse
if "%~1"=="" goto :start
if /i "%~1"=="--port" set "PORT=%~2"
shift
goto :parse

:start
echo.
echo [run] Starting server... open http://127.0.0.1:%PORT% in your browser.
echo [run] Press Ctrl+C in this window to stop the server.
echo.
rem Open the browser shortly after the server starts listening (set ERCS_NO_BROWSER=1 to skip).
if not defined ERCS_NO_BROWSER start "" /b cmd /c "ping -n 3 127.0.0.1 >nul & start "" http://127.0.0.1:%PORT%/"
"build\bin\ercs_server.exe" %*
set "CODE=%ERRORLEVEL%"
if not "%CODE%"=="0" (
    echo.
    echo [run] The server stopped with exit code %CODE%.
    pause
)
exit /b %CODE%
