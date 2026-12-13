@echo off
setlocal DisableDelayedExpansion
set "player=%~dp0Voxics-Mill.exe"
if not exist "%player%" set "player=%~dp0..\build\mill-win64\Voxics-Mill.exe"
if not exist "%player%" (
    echo Extract the player and this file into the same directory.
    exit /b 1
)
if not "%~2"=="" (
    echo Drop one .mill file at a time.
    exit /b 2
)
set "out=%~dp0Mill-measure-%RANDOM%-%RANDOM%"
mkdir "%out%" || exit /b 1
echo Recording 2,700 steps in "%out%"
if "%~1"=="" (
    "%player%" --bench --paced --frames 2700 --csv "%out%\frames.csv" >"%out%\report.txt" 2>&1
) else (
    "%player%" --bench --paced --frames 2700 --csv "%out%\frames.csv" --plan "%~f1" >"%out%\report.txt" 2>&1
)
set "status=%ERRORLEVEL%"
type "%out%\report.txt"
exit /b %status%
