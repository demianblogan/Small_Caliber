@echo off
rem Lies next to SmallCaliber.exe together with Measure.ps1, which does the work.
title Small Caliber measures its speed
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Measure.ps1"
echo.
pause
