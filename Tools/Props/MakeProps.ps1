# Makes the models of rocks and fences again: Assets/Models/Boulder.glb and so on. It takes about two minutes,
# most of them for the textures of the rocks.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Props/MakeProps.ps1 [-Python <path of python.exe>]
#
# Without -Python the one of Blender is used, which has numpy.

param([string]$Python = "$env:ProgramFiles\Blender Foundation\Blender 5.2\5.2\python\bin\python.exe")

$ErrorActionPreference = 'Stop'

$models = "$(Resolve-Path "$PSScriptRoot\..\..")\Assets\Models"

& $Python -I "$PSScriptRoot\MakeProps.py" $models
if ($LASTEXITCODE -ne 0) { throw 'Python could not make the props' }
