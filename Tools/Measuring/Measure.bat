@echo off
rem Lies next to SmallCaliber.exe. The game plays by itself in every mode and packs the results into Measurement.zip.
cd /d "%~dp0"
echo Small Caliber measures its speed. This takes two to three minutes.
echo Please do not touch the keyboard and the mouse. The game closes by itself.
start "" /wait SmallCaliber.exe --measure
if not exist Measurement mkdir Measurement
copy /y SmallCaliber.log Measurement > nul
echo Packing the results...
powershell -NoProfile -Command "Compress-Archive -Path Measurement -DestinationPath Measurement.zip -Force"
echo.
echo Done. Please send the file Measurement.zip back.
explorer /select,"%~dp0Measurement.zip"
pause
