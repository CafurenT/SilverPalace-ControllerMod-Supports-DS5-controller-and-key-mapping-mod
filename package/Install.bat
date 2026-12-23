@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
set "rc=%errorlevel%"
if not "%rc%"=="0" (echo Install failed. Exit code %rc%. Keep this window open for details. & pause)
exit /b %rc%
