# Makes one HTML page that shows models: Build/ModelPreview/Preview.html. It opens in a browser with a double click.
#
#   powershell -ExecutionPolicy Bypass -File Tools/ModelPreview/Generate.ps1 [-Models <.glb files>]
#
# Without -Models it shows those of the game. Several variants of one model can be compared side by side.

param([string[]]$Models)

$ErrorActionPreference = 'Stop'

$root = Resolve-Path "$PSScriptRoot\..\.."
if (-not $Models) { $Models = (Get-ChildItem "$root\Assets\Models\*.glb").FullName }

$list = foreach ($model in $Models)
{
    $data = [Convert]::ToBase64String([IO.File]::ReadAllBytes((Resolve-Path $model)))
    "{name:'$([IO.Path]::GetFileNameWithoutExtension($model))',data:'$data'}"
}

$output = "$root\Build\ModelPreview"
$null = New-Item -ItemType Directory -Force $output
$page = [IO.File]::ReadAllText("$PSScriptRoot\Preview.html").Replace('/*MODELS*/[]', '[' + ($list -join ',') + ']')
[IO.File]::WriteAllText("$output\Preview.html", $page)
Write-Output "Written: $output\Preview.html"
