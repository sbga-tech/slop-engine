@echo off
rem Bakes enhanced lighting (<map>.light) for a Left 4 Dead 2 map. See .tools\vrad_restir.ps1.
rem   .tools\vrad_restir.bat [-fast|-final|-restir_preview] [vrad_restir options] <map | map.bsp>
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0vrad_restir.ps1" %*
exit /b %ERRORLEVEL%
