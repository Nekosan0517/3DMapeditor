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
    $vsRoot = $null
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $detected = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($detected -and (Test-Path $detected)) {
            $vsRoot = $detected.Trim()
        }
    }
    if (-not $vsRoot) {
        $vsRoot = "C:\Program Files\Microsoft Visual Studio\2022\Community"
    }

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
        } else {
            Write-Host "[verify] Checking SYMBOL_INDEX.md..."
            & $indexScript -Check
            if ($LASTEXITCODE -ne 0) {
                Write-Error "[verify] SYMBOL_INDEX.md is out of date. Re-run with -FixIndex."
                exit $LASTEXITCODE
            }
        }
    }

    # Check 400-line limit on src/ files
    $maxSrcLines = 400
    $srcTargets = Get-ChildItem -Path (Join-Path $RepoRoot "src") -Recurse -File -Include *.h,*.hpp,*.cpp,*.c -ErrorAction SilentlyContinue
    $oversizedSrc = @()
    foreach ($sf in $srcTargets) {
        $lineCount = ([System.IO.File]::ReadAllLines($sf.FullName)).Count
        if ($lineCount -gt $maxSrcLines) {
            $oversizedSrc += [PSCustomObject]@{ File = $sf; Lines = $lineCount }
        }
    }
    if ($oversizedSrc.Count -gt 0) {
        foreach ($item in $oversizedSrc) {
            $rel = $item.File.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/')
            Write-Host ("[verify] src line limit exceeded (> {0} lines): {1} ({2} lines)" -f $maxSrcLines, $rel, $item.Lines)
        }
        exit 1
    }

    # Check 15KB (15360 bytes) limit on project Markdown files
    $maxMdBytes = 15360
    $mdTargets = @()
    $mdTargets += Get-ChildItem -Path $RepoRoot -File -Filter *.md -ErrorAction SilentlyContinue
    foreach ($sub in @("docs", "src", ".agents")) {
        $p = Join-Path $RepoRoot $sub
        if (Test-Path $p) {
            $mdTargets += Get-ChildItem -Path $p -Recurse -File -Filter *.md -ErrorAction SilentlyContinue
        }
    }
    $oversized = $mdTargets | Where-Object { $_.Length -gt $maxMdBytes }
    if ($oversized) {
        foreach ($f in $oversized) {
            $rel = $f.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/')
            Write-Host ("[verify] MD size limit exceeded (> {0} bytes): {1} ({2} bytes)" -f $maxMdBytes, $rel, $f.Length)
        }
        exit 1
    }

    Write-Host "[verify] OK"
    exit 0
}
finally {
    Pop-Location
}
