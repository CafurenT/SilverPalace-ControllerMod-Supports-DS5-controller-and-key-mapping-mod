@echo off
rem Build the proxy DLL and config tool into package\. Requires VS Build Tools (x64) + Windows SDK with GameInput.h.
setlocal
cd /d "%~dp0"
set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VSDEVCMD=%%i\Common7\Tools\VsDevCmd.bat"
call "%VSDEVCMD%" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist build mkdir build
cl /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 src\proxy\xinput_proxy.cpp /LD /Fo:build\ /Fe:package\xinput1_4.dll /link /DEF:src\proxy\xinput1_4.def /IMPLIB:build\xinput1_4.lib /SUBSYSTEM:WINDOWS GameInput.lib Xinput.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /D_WIN32_WINNT=0x0A00 src\config\SilverPalaceControllerConfig.cpp /Fo:build\ /Fe:package\SilverPalaceControllerConfig.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib uxtheme.lib dwmapi.lib shlwapi.lib advapi32.lib gdiplus.lib || exit /b 1
echo Build OK: package\xinput1_4.dll, package\SilverPalaceControllerConfig.exe
