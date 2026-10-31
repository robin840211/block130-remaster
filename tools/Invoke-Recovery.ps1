[CmdletBinding()]
param(
    [string]$Python = 'C:\Python38\python.exe',
    [string]$JavaHome = '',
    [string]$GhidraHome = '',
    [switch]$AssetsOnly
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$generatedRoot = Join-Path $projectRoot 'analysis\generated'
$recoveryRoot = Join-Path $projectRoot 'toolchain.local\recovery'
$originalExe = Join-Path $projectRoot 'block130\block130.exe'
& $Python (Join-Path $PSScriptRoot 'recover_assets.py') extract --exe $originalExe --output $generatedRoot
if ($LASTEXITCODE -ne 0) { throw 'Asset extraction failed' }
if ($AssetsOnly) { return }
if (-not $JavaHome) {
    $JavaHome = (Get-ChildItem -LiteralPath (Join-Path $recoveryRoot 'jdk') -Directory | Select-Object -First 1).FullName
}
if (-not $GhidraHome) {
    $GhidraHome = (Get-ChildItem -LiteralPath (Join-Path $recoveryRoot 'ghidra') -Directory | Select-Object -First 1).FullName
}
$headless = Join-Path $GhidraHome 'support\analyzeHeadless.bat'
if (-not (Test-Path -LiteralPath $headless)) { throw 'Set -GhidraHome to the portable Ghidra directory' }
if (-not (Test-Path -LiteralPath (Join-Path $JavaHome 'bin\java.exe'))) { throw 'Set -JavaHome to a JDK 21 directory' }
$headlessArgs = @($recoveryRoot, 'block130_analysis')
if (Test-Path -LiteralPath (Join-Path $recoveryRoot 'block130_analysis.gpr')) {
    $headlessArgs += @('-process', 'block130.exe', '-noanalysis')
} else {
    $headlessArgs += @('-import', $originalExe, '-analysisTimeoutPerFile', '300')
}
$headlessArgs += @('-scriptPath', $PSScriptRoot, '-postScript', 'ExportRecovered.java', $generatedRoot)
$previousJavaHome = $env:JAVA_HOME
$previousPath = $env:PATH
try {
    $env:JAVA_HOME = $JavaHome
    $env:PATH = (Join-Path $JavaHome 'bin') + ';' + $env:PATH
    $headlessOutput = & $headless @headlessArgs 2>&1
    $headlessExitCode = $LASTEXITCODE
    $headlessOutput | ForEach-Object { $_.ToString() } | Set-Content -LiteralPath (Join-Path $recoveryRoot 'ghidra-headless.log') -Encoding UTF8
    if ($headlessExitCode -ne 0) { throw "Ghidra exit code: $headlessExitCode" }
} finally {
    $env:JAVA_HOME = $previousJavaHome
    $env:PATH = $previousPath
}
& $Python (Join-Path $PSScriptRoot 'summarize_decompilation.py') $generatedRoot
if ($LASTEXITCODE -ne 0) { throw 'Source map generation failed' }
