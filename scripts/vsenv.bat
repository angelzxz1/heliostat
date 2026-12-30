@echo off
rem Ejecuta un comando con el compilador de Visual Studio 2022 preparado: scripts\vsenv.bat cmake -B build
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "RS_VS=%%i"
if not defined RS_VS echo Visual Studio 2022 con C++ no encontrado & exit /b 1
call "%RS_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
%*
exit /b %ERRORLEVEL%
