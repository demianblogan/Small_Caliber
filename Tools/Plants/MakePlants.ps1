# Makes the models of trees and bushes again: Assets/Models/Oak.glb and so on. It takes about half a minute.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Plants/MakePlants.ps1 [-Python <path of python.exe>]
#
# Without -Python the one of Blender is used, which has numpy.

param([string]$Python = "$env:ProgramFiles\Blender Foundation\Blender 5.2\5.2\python\bin\python.exe")

$ErrorActionPreference = 'Stop'

$models = "$(Resolve-Path "$PSScriptRoot\..\..")\Assets\Models"

& $Python -I "$PSScriptRoot\MakePlants.py" $models
if ($LASTEXITCODE -ne 0) { throw 'Python could not make the plants' }
