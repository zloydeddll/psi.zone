@echo off
setlocal
rem Copies the mod folder PsiZone (config.cpp, scripts, gui, data) to P:\PsiZone for Addon Builder.
rem Run it from the repository folder (double click), not from drive P:.
cd /d "%~dp0.."
if not exist P:\ goto nop
if not exist "PsiZone\config.cpp" goto norepo
xcopy "PsiZone" "P:\PsiZone\" /E /I /Y /Q
echo.
echo DONE: P:\PsiZone. Next: tools\convert_textures.bat, then Addon Builder (source P:\PsiZone, prefix PsiZone).
if not "%~1"=="nopause" pause
exit /b 0

:nop
echo ERROR: drive P: is not mounted. Run DayZ Tools - Workdrive - Mount.
if not "%~1"=="nopause" pause
exit /b 1

:norepo
echo ERROR: PsiZone\config.cpp not found in %CD%. Run this file from the repository folder.
if not "%~1"=="nopause" pause
exit /b 1
