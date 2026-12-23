@echo off
setlocal
echo Repairing Silver Palace Controller Mod...
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Force
set "rc=%errorlevel%"
if not "%rc%"=="0" (echo Repair failed. Exit code %rc%. Keep this window open for details. & pause)
exit /b %rc%
