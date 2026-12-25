# Makes the models of the game again: Assets/Models/*.glb. Baking the textures takes a few minutes.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Blender/MakeModels.ps1 [-Draft] [-Blender <path of blender.exe>]
#
# -Draft bakes small textures: faster and good enough to judge the look, but not to be committed.

param([switch]$Draft, [string]$Blender = "$env:ProgramFiles\Blender Foundation\Blender 5.2\blender.exe")

$ErrorActionPreference = 'Stop'

$models = "$(Resolve-Path "$PSScriptRoot\..\..")\Assets\Models"
$null = New-Item -ItemType Directory -Force $models

& $Blender --background --python-exit-code 1 --python "$PSScriptRoot\MakePlayerTank.py" -- "$models\PlayerTank.glb" $(if ($Draft) { 'draft' }) |
    Where-Object { $_ -match '^MODEL|Error|File "' }
if ($LASTEXITCODE -ne 0) { throw 'Blender could not make the model' }
