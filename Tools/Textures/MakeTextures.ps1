# Makes the textures of the game that belong to no model again: Assets/Textures/*.png. It takes less than a minute.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Textures/MakeTextures.ps1 [-Python <path of python.exe>]
#
# Without -Python the one of Blender is used, which has numpy.

param([string]$Python = "$env:ProgramFiles\Blender Foundation\Blender 5.2\5.2\python\bin\python.exe")

$ErrorActionPreference = 'Stop'

$textures = "$(Resolve-Path "$PSScriptRoot\..\..")\Assets\Textures"

& $Python -I "$PSScriptRoot\MakeGroundTextures.py" $textures
if ($LASTEXITCODE -ne 0) { throw 'Python could not make the textures' }
