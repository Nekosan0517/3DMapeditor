param(
    [ValidateSet("x64-debug", "x64-release")]
    [string]$Preset = "x64-debug",
    [switch]$Configure,
    [switch]$SkipIndex,
    [switch]$FixIndex
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
Push-Location $RepoRoot

try {
    $vsRoot = "C:\Program Files\Microsoft Visual Studio\2022\Community"
    $vcvars = Join-Path $vsRoot "VC\Auxiliary\Build\vcvars64.bat"
    $cmake  = Join-Path $vsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"

    if (-not (Test-Path $vcvars)) {
        Write-Error "vcvars64.bat not found at: $vcvars"
        exit 1
    }
    if (-not (Test-Path $cmake)) {
        $cmd = Get-Command cmake -ErrorAction SilentlyContinue
        if ($cmd) { $cmake = $cmd.Source } else {
            Write-Error "cmake.exe not found."
            exit 1
        }
    }

    $buildCmd = "`"$vcvars`" >nul"
    if ($Configure -or -not (Test-Path (Join-Path $RepoRoot "build\$Preset\build.ninja"))) {
        $buildCmd += " && `"$cmake`" --preset $Preset"
    }
    $buildCmd += " && `"$cmake`" --build --preset $Preset"

    Write-Host "[verify] Building preset: $Preset"
    & cmd.exe /C $buildCmd
    if ($LASTEXITCODE -ne 0) {
        Write-Error "[verify] Build failed (exit code $LASTEXITCODE)."
        exit $LASTEXITCODE
    }

    if (-not $SkipIndex) {
        $indexScript = Join-Path $PSScriptRoot "generate_index.ps1"
        if ($FixIndex) {
            Write-Host "[verify] Updating SYMBOL_INDEX.md..."
            & $indexScript
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        }
        Write-Host "[verify] Checking SYMBOL_INDEX.md..."
        & $indexScript -Check
        if ($LASTEXITCODE -ne 0) {
            Write-Error "[verify] SYMBOL_INDEX.md is out of date. Re-run with -FixIndex."
            exit $LASTEXITCODE
        }
    }

    Write-Host "[verify] OK"
    exit 0
}
finally {
    Pop-Location
}
