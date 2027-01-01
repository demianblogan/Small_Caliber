# Makes the models of the game again: Assets/Models/*.glb. Baking takes about six minutes for a tank.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Blender/MakeModels.ps1 [-Tanks <names>] [-Draft]
#       [-Blender <path of blender.exe>]
#
# Without -Tanks all of them are made: PlayerTank, Scout and Grunt.
# -Draft bakes small textures: faster and good enough to judge the look, but not to be committed.

param([string[]]$Tanks, [switch]$Draft, [string]$Blender = "$env:ProgramFiles\Blender Foundation\Blender 5.2\blender.exe")

$ErrorActionPreference = 'Stop'

$models = "$(Resolve-Path "$PSScriptRoot\..\..")\Assets\Models"
$null = New-Item -ItemType Directory -Force $models

function Invoke-Generator([string]$Script, [string[]]$Arguments) {
    if ($Draft) { $Arguments += 'draft' }
    & $Blender --background --python-exit-code 1 --python "$PSScriptRoot\$Script" -- $Arguments |
        Where-Object { $_ -match '^MODEL|Error|File "' }
    if ($LASTEXITCODE -ne 0) { throw 'Blender could not make the model' }
}

if (-not $Tanks -or $Tanks -contains 'PlayerTank') { Invoke-Generator 'MakePlayerTank.py' "$models\PlayerTank.glb" }
foreach ($tank in 'Scout', 'Grunt') {
    if (-not $Tanks -or $Tanks -contains $tank) { Invoke-Generator 'MakeEnemyTanks.py' $tank, "$models\$tank.glb" }
}
