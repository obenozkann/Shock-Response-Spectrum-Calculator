param(
    [ValidateSet('both','x64','x86')] [string]$Arch = 'both',
    [string]$Compiler64 = 'g++.exe',
    [string]$Compiler32 = 'C:\MinGW\bin\g++.exe'
)
$ErrorActionPreference = 'Stop'
function Build-SrsLibrary([string]$target, [string]$compiler, [string]$triple) {
    $machine = & $compiler -dumpmachine
    if ($LASTEXITCODE -ne 0 -or $machine -ne $triple) {
        throw "Expected $triple, got $machine from $compiler"
    }
    $dest = Join-Path $PSScriptRoot "bin\$target"
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    $dll = Join-Path $dest 'Srs.dll'
    $src = Join-Path $PSScriptRoot 'Srs.cpp'
    $originalPath = $env:Path
    try {
        $compilerPath = (Get-Command $compiler -CommandType Application | Select-Object -First 1).Source
        $env:Path = (Split-Path -Parent $compilerPath) + ';' + $originalPath
        & $compilerPath -std=c++17 -O3 -Wall -Wextra -Wpedantic -shared -static -s $src -o $dll
        if ($LASTEXITCODE -ne 0) { throw "Build failed for $target" }
    } finally {
        $env:Path = $originalPath
    }
    Write-Output $dll
}
if ($Arch -ne 'x86') { Build-SrsLibrary 'x64' $Compiler64 'x86_64-w64-mingw32' }
if ($Arch -ne 'x64') { Build-SrsLibrary 'x86' $Compiler32 'i686-w64-mingw32' }
