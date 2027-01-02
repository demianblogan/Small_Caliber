# Measures the game on another computer without anybody in front of it. Measure.bat starts this with a double click.
#
# The game plays by itself several times, once in every mode of anti-aliasing each time. It is started anew for every round.
# At the end everything lies in Results.zip: the reports, the logs, pictures and how hard the video card worked.

$ErrorActionPreference = 'Stop'
$folder = $PSScriptRoot
$results = Join-Path $folder 'Results'
$archive = Join-Path $folder 'Results.zip'
$maxMinutes = 10 # For one round. A game that hangs must not stop the others

$rounds = @(
    @{ Name = '1 Level'; Arguments = '--measure --level TheScouts'; Output = 'MeasurementOfTheScouts' }
    @{ Name = '2 Battle'; Arguments = '--measure --battle'; Output = 'MeasurementOfTheScoutsInBattle' }
    @{ Name = '3 Battle near'; Arguments = '--measure --battle --near'; Output = 'MeasurementOfTheScoutsInBattleNear' }
    # The same as at the start: shows whether the computer has become slower because it is warm.
    @{ Name = '4 Level again'; Arguments = '--measure --level TheScouts --mode Off'; Output = 'MeasurementOfTheScouts' }
)

# All pictures as the game saves them would be almost one gigabyte.
function Save-SmallPictures([string]$from, [string]$to) {
    Add-Type -AssemblyName System.Drawing
    $encoder = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
    $quality = New-Object Drawing.Imaging.EncoderParameters 1
    $quality.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 92L
    foreach ($file in Get-ChildItem -LiteralPath $from -Filter '*.png') {
        if ($file.BaseName -notmatch ' (driving|standing)$') { continue }
        $picture = [Drawing.Image]::FromFile($file.FullName)
        try { $picture.Save((Join-Path $to ($file.BaseName + '.jpg')), $encoder, $quality) } finally { $picture.Dispose() }
    }
}

# Only cards of NVIDIA have this program. Without it the rest works as well.
function Start-CardLog([string]$path) {
    $program = Get-Command nvidia-smi -ErrorAction SilentlyContinue
    if (-not $program) { return $null }

    $fields = 'timestamp,name,driver_version,pstate,utilization.gpu,clocks.gr,clocks.mem,temperature.gpu,power.draw,memory.used'
    return Start-Process $program.Source -ArgumentList "--query-gpu=$fields --format=csv -l 1" -RedirectStandardOutput $path `
        -WindowStyle Hidden -PassThru
}

Write-Host 'Small Caliber measures its speed.'
Write-Host 'Please close all other programs first, above all games, videos and browsers: they would take a part of the speed.'
Write-Host "The game starts and closes by itself $($rounds.Count) times. Please do not touch the keyboard and the mouse."
Write-Host 'You can leave the computer alone until this window says DONE.'
Write-Host ''

foreach ($old in $results, $archive) { if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force } }
New-Item -ItemType Directory $results | Out-Null
$notes = @("Started: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")

foreach ($round in $rounds) {
    Write-Host "$($round.Name)..."
    $target = Join-Path $results $round.Name
    $output = Join-Path $folder $round.Output
    New-Item -ItemType Directory $target | Out-Null
    if (Test-Path -LiteralPath $output) { Remove-Item -LiteralPath $output -Recurse -Force }

    $watch = [Diagnostics.Stopwatch]::StartNew()
    $cardLog = $null
    try {
        $cardLog = Start-CardLog (Join-Path $target 'VideoCard.csv')
        $game = Start-Process (Join-Path $folder 'SmallCaliber.exe') -ArgumentList $round.Arguments -WorkingDirectory $folder -PassThru
        $null = $game.Handle # Otherwise the exit code is lost
        if ($game.WaitForExit($maxMinutes * 60000)) {
            $end = "exit code $($game.ExitCode)"
        } else {
            $game.Kill()
            $end = "stopped after $maxMinutes minutes"
        }
    } catch {
        $end = "failed: $($_.Exception.Message)"
    } finally {
        if ($cardLog -and -not $cardLog.HasExited) { $cardLog.Kill() }
    }
    $notes += "$($round.Name): $end, $([int]$watch.Elapsed.TotalSeconds) s"

    # One round without results must not take those of the others with it.
    try {
        Copy-Item -LiteralPath (Join-Path $folder 'SmallCaliber.log') -Destination $target
        Copy-Item -LiteralPath (Join-Path $output 'Report.txt') -Destination $target
        Save-SmallPictures $output $target
        Remove-Item -LiteralPath $output -Recurse -Force
    } catch {
        $notes += "    $($_.Exception.Message)"
    }
}

$notes += "Finished: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
$notes | Set-Content -Encoding utf8 (Join-Path $results 'Notes.txt')

Write-Host 'Packing the results...'
Compress-Archive -Path $results -DestinationPath $archive -Force
Write-Host ''
Write-Host 'DONE. Please send the file Results.zip.' -ForegroundColor Green
Start-Process explorer.exe "/select,`"$archive`""
