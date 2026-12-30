param([ValidateSet('both','x64','x86')] [string]$Arch = 'both')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    foreach ($target in 'x64','x86') {
        if ($Arch -ne 'both' -and $Arch -ne $target) { continue }
        $exe = "bin\$target\Demo.exe"
        & $csc /nologo "/platform:$target" "/out:$exe" examples\Srs.cs examples\Demo.cs
        if ($LASTEXITCODE -ne 0) { throw "C# build failed for $target" }
        & ".\$exe"
        if ($LASTEXITCODE -ne 0) { throw "C# test failed for $target" }
    }
    python -B tests\test_srs.py
    if ($LASTEXITCODE -ne 0) { throw 'Python tests failed' }
} finally {
    Pop-Location
}
