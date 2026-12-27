@echo off
rem Runs the program from the project folder so shaders/ and config.ini are found.
cd /d "%~dp0"
if exist build\AmusementPark.exe (
    build\AmusementPark.exe
) else if exist build\Release\AmusementPark.exe (
    build\Release\AmusementPark.exe
) else (
    echo AmusementPark.exe not found - build it first with build_msvc.bat or build_mingw.bat
    pause
)
