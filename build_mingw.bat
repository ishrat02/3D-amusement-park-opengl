@echo off
rem ===========================================================================
rem  Builds AmusementPark.exe with MinGW g++ (g++ must be on the PATH).
rem ===========================================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"
if not exist build mkdir build

set SOURCES=
for /r src %%f in (*.cpp) do set SOURCES=!SOURCES! "%%f"

echo [build] compiling with g++ ...
g++ -std=gnu++14 -O2 -Wall -Isrc -DNOMINMAX -DWIN32_LEAN_AND_MEAN %SOURCES% -o build\AmusementPark.exe ^
    -lopengl32 -lgdi32 -luser32 -lwinmm -static-libgcc -static-libstdc++ -Wl,--large-address-aware
if errorlevel 1 (
    echo [build] FAILED
    exit /b 1
)
echo [build] OK - run with run.bat  (or build\AmusementPark.exe from this folder)
endlocal
