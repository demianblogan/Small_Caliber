@echo off
rem Lies next to SmallCaliber.exe. The game plays by itself in every mode and writes the folder Measurement.
cd /d "%~dp0"
echo Small Caliber measures its speed. This takes one to two minutes.
echo Please do not touch the keyboard and the mouse. The game closes by itself.
start "" /wait SmallCaliber.exe --measure
if not exist Measurement mkdir Measurement
copy /y SmallCaliber.log Measurement > nul
echo.
echo Done. Please send the whole folder Measurement back.
explorer "%~dp0Measurement"
pause
