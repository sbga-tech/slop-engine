@echo off
rem Bakes enhanced lighting for every map inside Left 4 Dead 2 add-on VPKs. See .tools\vrad_restir_addons.ps1.
rem   .tools\vrad_restir_addons.bat [vrad_restir options] [-map name ...] [addon.vpk ...]
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0vrad_restir_addons.ps1" %*
exit /b %ERRORLEVEL%
