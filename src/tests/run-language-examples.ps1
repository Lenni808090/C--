param(
    [string]$Runtime = 'native-jit/cmake-build-clang64-debug/cmm_runtime.exe'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$runtimePath = if ([System.IO.Path]::IsPathRooted($Runtime)) { $Runtime } else { Join-Path $root $Runtime }
$compilerPath = Join-Path $root 'bin/Debug/net10.0/C--.dll'
if (-not (Test-Path -LiteralPath $compilerPath)) { throw 'Build the compiler with dotnet build first.' }
if (-not (Test-Path -LiteralPath $runtimePath)) { throw 'Build the native runtime first.' }

$expected = [ordered]@{
    'hello'     = @('42', 'true', 'A', 'returned value 0')
    'functions' = @('120', '8', '7', 'returned value 0')
    'operators' = @('14', '3', '1', 'false', 'true', 'true', 'true', 'true', 'true', 'returned value 0')
    'scope'     = @('100', '5', '0', '1', '2', 'returned value 0')
    'control'   = @('1', '3', 'returned value 0')
    'sum'       = @('20', 'returned value 20')
    'arrays'    = @('0', '9', '16', 'false', 'true', 'returned value 0')
    'gc-stress' = @('42', '99', '7', '13', '256', 'returned value 0')
}

$testDir = Join-Path $root ('obj/language-examples-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testDir | Out-Null
Push-Location $testDir
try {
    foreach ($name in $expected.Keys) {
        $caseDir = Join-Path $testDir $name
        New-Item -ItemType Directory -Path $caseDir | Out-Null
        Push-Location $caseDir
        try {
            & dotnet $compilerPath (Join-Path $root "examples/$name.cminus") *> compiler.log
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath output.cmm)) {
                throw "Compiler failed for $name; see $caseDir/compiler.log"
            }
            $output = @(& $runtimePath output.cmm)
            if ($LASTEXITCODE -ne 0) { throw "Runtime failed for $name" }
            $output | Set-Content -Encoding utf8 runtime.log
            $tail = @($output | Select-Object -Last $expected[$name].Count)
            if (($tail -join "`n") -cne ($expected[$name] -join "`n")) {
                throw "Output mismatch for $name; see $caseDir/runtime.log"
            }
            Write-Output "PASS: $name"
        } finally { Pop-Location }
    }

    $badDir = Join-Path $testDir 'invalid-mutability'
    New-Item -ItemType Directory -Path $badDir | Out-Null
    Push-Location $badDir
    try {
        'meth Main() { value: int = 5; value = 6; }' | Set-Content -Encoding utf8 invalid.cminus
        $diagnostics = @(& dotnet $compilerPath invalid.cminus)
        $diagnostics | Set-Content -Encoding utf8 compiler.log
        if (($diagnostics -join "`n") -notmatch 'BND014' -or (Test-Path -LiteralPath output.cmm)) {
            throw 'Invalid reassignment was not correctly rejected.'
        }
        Write-Output 'PASS: invalid immutable reassignment'
    } finally { Pop-Location }
    Write-Output "PASS: all language examples; logs under $testDir"
} finally { Pop-Location }
