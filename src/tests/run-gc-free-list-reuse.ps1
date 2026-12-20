param(
    [string]$Clang = 'C:/msys64/clang64/bin/clang.exe',
    [ValidateRange(1, 60)]
    [int]$TimeoutSeconds = 5
)

$ErrorActionPreference = 'Stop'
$repo = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$buildDir = Join-Path $repo 'obj/gc-free-list-reuse'
New-Item -ItemType Directory -Path $buildDir -Force | Out-Null

Push-Location $repo
try {
    dotnet build (Join-Path $repo 'C--.csproj') --nologo
    if ($LASTEXITCODE -ne 0) { throw 'Compiler build failed.' }

    # Build only the interpreter sources needed for the heap regression.
    $objects = @()
    foreach ($name in @('arena', 'Gc', 'Heap', 'loader', 'main', 'natives', 'value', 'VM')) {
        $objectPath = Join-Path $buildDir ($name + '.o')
        & $Clang -std=c11 -g -Wall -Wextra -Wpedantic -c (Join-Path $repo "native-jit/$name.c") -o $objectPath
        if ($LASTEXITCODE -ne 0) { throw "Native compilation failed: $name" }
        $objects += $objectPath
    }
    $runtime = Join-Path $buildDir 'interpreter.exe'
    & $Clang @objects -o $runtime
    if ($LASTEXITCODE -ne 0) { throw 'Native link failed.' }

    $heapTestObject = Join-Path $buildDir 'heap_reuse_test.o'
    & $Clang -std=c11 -g -Wall -Wextra -Wpedantic -I (Join-Path $repo 'native-jit') -c (Join-Path $repo 'native-jit/tests/heap_reuse_test.c') -o $heapTestObject
    if ($LASTEXITCODE -ne 0) { throw 'Heap test compilation failed.' }
    $heapTestObjects = @($objects | Where-Object { [System.IO.Path]::GetFileName($_) -ne 'main.o' }) + @($heapTestObject)
    $heapTest = Join-Path $buildDir 'heap_reuse_test.exe'
    & $Clang @heapTestObjects -o $heapTest
    if ($LASTEXITCODE -ne 0) { throw 'Heap test link failed.' }

    Set-Location $buildDir
    $bytecode = Join-Path $buildDir 'output.cmm'
    if (Test-Path -LiteralPath $bytecode) { Remove-Item -LiteralPath $bytecode }
    & dotnet (Join-Path $repo 'bin/Debug/net10.0/C--.dll') (Join-Path $PSScriptRoot 'gc-free-list-reuse.cminus') *> compiler.log
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $bytecode)) {
        throw "Test compilation failed. See $buildDir/compiler.log"
    }

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = $runtime
    $startInfo.Arguments = '"' + $bytecode + '"'
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $process = [System.Diagnostics.Process]::Start($startInfo)
    try {
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $finished = $process.WaitForExit($TimeoutSeconds * 1000)
        if (-not $finished) {
            $process.Kill()
            $process.WaitForExit()
        }
        [System.IO.File]::WriteAllText((Join-Path $buildDir 'runtime.stdout.log'), $stdout.Result)
        [System.IO.File]::WriteAllText((Join-Path $buildDir 'runtime.stderr.log'), $stderr.Result)
        if (-not $finished) {
            throw "FAIL: interpreter timed out after $TimeoutSeconds seconds. Expected: returned value 43."
        }
        if ($process.ExitCode -ne 0 -or $stdout.Result -notmatch 'returned value 43\s*$') {
            throw "FAIL: exit code $($process.ExitCode). Expected: returned value 43. See $buildDir/runtime.*.log"
        }
        Write-Output 'PASS: returned value 43'
    }
    finally {
        if (-not $process.HasExited) {
            $process.Kill()
            $process.WaitForExit()
        }
        $process.Dispose()
    }
    $heapStartInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $heapStartInfo.FileName = $heapTest
    $heapStartInfo.UseShellExecute = $false
    $heapStartInfo.CreateNoWindow = $true
    $heapProcess = [System.Diagnostics.Process]::Start($heapStartInfo)
    try {
        if (-not $heapProcess.WaitForExit($TimeoutSeconds * 1000)) {
            $heapProcess.Kill()
            $heapProcess.WaitForExit()
            throw 'FAIL: heap unit tests timed out.'
        }
        if ($heapProcess.ExitCode -ne 0) { throw 'FAIL: heap unit tests failed.' }
        Write-Output 'PASS: heap splitting, exact fits, small remainders and GC walks'
    }
    finally {
        if (-not $heapProcess.HasExited) {
            $heapProcess.Kill()
            $heapProcess.WaitForExit()
        }
        $heapProcess.Dispose()
    }
}
finally {
    Pop-Location
}
