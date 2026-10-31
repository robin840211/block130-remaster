$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'obj'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$vcvars = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat'
if (-not (Test-Path -LiteralPath $vcvars)) { throw "MSVC x86 environment not found: $vcvars" }
$source = Join-Path $root 'src\compat.c'
$exports = Join-Path $root 'src\compat.def'
Push-Location $build
try {
    $buildCommand = '"' + $vcvars + '" >nul && cl /nologo /O2 /MT /LD /W4 /WX "' + $source + '" /link /DEF:"' + $exports + '" /OUT:B130D.dll'
    & $env:ComSpec /d /s /c $buildCommand
    if ($LASTEXITCODE -ne 0) { throw "MSVC build failed: $LASTEXITCODE" }
    $metadata = [ordered]@{
        source_sha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
        exports_sha256 = (Get-FileHash -LiteralPath $exports -Algorithm SHA256).Hash.ToLowerInvariant()
        binary_sha256 = (Get-FileHash -LiteralPath (Join-Path $build 'B130D.dll') -Algorithm SHA256).Hash.ToLowerInvariant()
    }
    $metadata | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $build 'build-manifest.json') -Encoding UTF8
} finally { Pop-Location }
