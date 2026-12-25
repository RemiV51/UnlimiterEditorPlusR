@echo off
rem Builds build\UnlimiterEditorPlus.dll (32-bit, system DLLs only).
rem "build.bat developer" also logs the interface and writes the list of allowed blocks next to the log.
set EXTRA=
if "%1"=="developer" set EXTRA=/DDEVELOPER
cd /d "%~dp0"
rem The 32-bit C++ compiler of the newest Visual Studio or Build Tools that is installed
set VC_DIR=
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VC_DIR=%%i
if not defined VC_DIR echo Visual Studio with C++ was not found& exit /b 1
call "%VC_DIR%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul || exit /b 1
if not exist build mkdir build
rc /nologo /fo build\version.res src\version.rc || exit /b 1
cl /nologo /W4 /O2 /MT /LD /D_CRT_SECURE_NO_WARNINGS %EXTRA% src\editor_plus.cpp build\version.res /Fobuild\ /Febuild\UnlimiterEditorPlus.dll /link /MACHINE:X86
