@echo off
setlocal enabledelayedexpansion
set "VCVARS="

rem Locate vcvars64.bat via vswhere (Visual Studio 2017+ / Build Tools)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not defined VCVARS (
    if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS (
    echo Could not find vcvars64.bat. Run this from an "x64 Native Tools Command Prompt".
    exit /b 1
)

call "%VCVARS%" >nul
cd /d "%~dp0"
cl /nologo /O1 /Os /GS- /GR- /EHs-c- /Gy /Gw /GF /MD /W3 /DUNICODE /D_UNICODE fanlight.c /Fe:fanlight.exe /link /OPT:REF /OPT:ICF hid.lib setupapi.lib
if errorlevel 1 exit /b 1
del /q fanlight.obj 2>nul
echo Built fanlight.exe
