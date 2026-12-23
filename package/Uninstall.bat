@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0uninstall.ps1" %*
set "rc=%errorlevel%"
if not "%rc%"=="0" (echo Uninstall failed. Exit code %rc%. Keep this window open for details. & pause)
exit /b %rc%
