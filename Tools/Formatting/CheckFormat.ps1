# Checks that all our C++ and HLSL files are formatted as .clang-format asks. CI runs it for every pull request.
#
#   powershell -ExecutionPolicy Bypass -File Tools/Formatting/CheckFormat.ps1         only checks
#   powershell -ExecutionPolicy Bypass -File Tools/Formatting/CheckFormat.ps1 -Fix    formats the files
param(
    [switch]$Fix
)

$root = Resolve-Path (Join-Path $PSScriptRoot '../..')

# The clang-format of Visual Studio: the editor formats with the same one, so both always agree.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$clangFormat = & $vswhere -latest -products * -find 'VC/Tools/Llvm/x64/bin/clang-format.exe' | Select-Object -First 1

if (-not $clangFormat)
{
    Write-Host 'clang-format was not found. Install "C++ Clang tools for Windows" in the Visual Studio Installer.'
    exit 1
}

# Files known to Git and new ones that are not ignored. ThirdParty/ is not ours and keeps its own formatting.
$files = @(git -C $root ls-files --cached --others --exclude-standard -- '*.cpp' '*.h' '*.hlsl' '*.hlsli' ':!ThirdParty' |
    ForEach-Object { Join-Path $root $_ } | Where-Object { Test-Path $_ })

& $clangFormat --version

if ($files.Count -eq 0)
{
    Write-Host 'No files were found to check.'
    exit 1
}

if ($Fix)
{
    & $clangFormat -i $files
    $exitCode = $LASTEXITCODE
    Write-Host "Formatted $($files.Count) files."
    exit $exitCode
}

& $clangFormat --dry-run --Werror $files

if ($LASTEXITCODE -ne 0)
{
    Write-Host 'Some files are not formatted. Run Tools/Formatting/CheckFormat.ps1 -Fix.'
    exit 1
}

Write-Host "All $($files.Count) files are formatted."
exit 0
