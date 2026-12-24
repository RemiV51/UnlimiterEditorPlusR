@echo off
rem Builds build\UnlimiterEditorPlus.dll (32-bit, system DLLs only).
rem "build.bat developer" also logs the interface and writes the list of allowed blocks next to the log.
set EXTRA=
if "%1"=="developer" set EXTRA=/DDEVELOPER
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
rc /nologo /fo build\version.res src\version.rc || exit /b 1
cl /nologo /W4 /O2 /MT /LD /D_CRT_SECURE_NO_WARNINGS %EXTRA% src\editor_plus.cpp build\version.res /Fobuild\ /Febuild\UnlimiterEditorPlus.dll /link /MACHINE:X86
