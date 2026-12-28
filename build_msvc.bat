@echo off
rem ===========================================================================
rem  Builds AmusementPark.exe with the Visual Studio C++ compiler (cl.exe).
rem  Works from a normal command prompt: Visual Studio is located with vswhere.
rem ===========================================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"

where cl >nul 2>nul
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" (
        echo [build] vswhere.exe not found - please install Visual Studio with "Desktop development with C++".
        exit /b 1
    )
    for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
    if not defined VSPATH (
        echo [build] No Visual Studio installation with C++ tools found.
        exit /b 1
    )
    call "!VSPATH!\VC\Auxiliary\Build\vcvars64.bat" >nul
)

if not exist build mkdir build
if not exist build\obj mkdir build\obj

set SOURCES=
for /r src %%f in (*.cpp) do set SOURCES=!SOURCES! "%%f"

echo [build] compiling...
cl /nologo /std:c++14 /O2 /EHsc /MD /W3 /utf-8 /MP /Isrc /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS ^
   %SOURCES% /Fo:build\obj\ /Fe:build\AmusementPark.exe ^
   /link opengl32.lib gdi32.lib user32.lib winmm.lib
if errorlevel 1 (
    echo [build] FAILED
    exit /b 1
)
echo [build] OK - run with run.bat  (or build\AmusementPark.exe from this folder)
endlocal
