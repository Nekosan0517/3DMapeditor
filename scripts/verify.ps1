param(
    [ValidateSet("x64-debug", "x64-release")]
    [string]$Preset = "x64-debug",
    [switch]$Configure,
    [switch]$Clean,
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
    if ($Clean) {
        $buildCmd += " && `"$cmake`" --build --preset $Preset --target clean"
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

    # 1. Check CMakeLists.txt source registration sync with src/**/*.cpp
    $cmakePath = Join-Path $RepoRoot "CMakeLists.txt"
    $cmakeText = [System.IO.File]::ReadAllText($cmakePath)
    $listedCpp = [regex]::Matches($cmakeText, 'src/[A-Za-z0-9_/]+\.cpp') | ForEach-Object { $_.Value } | Sort-Object -Unique
    $actualCpp = Get-ChildItem -Path (Join-Path $RepoRoot "src") -Recurse -File -Filter *.cpp |
        ForEach-Object { $_.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/') } | Sort-Object
    $cppDiff = Compare-Object -ReferenceObject @($listedCpp) -DifferenceObject @($actualCpp)
    if ($cppDiff) {
        foreach ($d in $cppDiff) {
            if ($d.SideIndicator -eq "=>") {
                Write-Host "[verify] Unregistered .cpp not in CMakeLists.txt: $($d.InputObject)"
            } else {
                Write-Host "[verify] Missing .cpp listed in CMakeLists.txt: $($d.InputObject)"
            }
        }
        exit 1
    }

    # 2. Check 400-line hard limit (320-line soft warning) & UTF-8 no-BOM on src/ files
    $maxSrcLines = 400
    $warnSrcLines = 320
    $srcTargets = Get-ChildItem -Path (Join-Path $RepoRoot "src") -Recurse -File -Include *.h,*.hpp,*.cpp,*.c -ErrorAction SilentlyContinue | Sort-Object FullName
    $oversizedSrc = @()
    $bomSrc = @()
    foreach ($sf in $srcTargets) {
        $rel = $sf.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/')
        $lineCount = ([System.IO.File]::ReadAllLines($sf.FullName)).Count
        if ($lineCount -gt $maxSrcLines) {
            $oversizedSrc += [PSCustomObject]@{ Rel = $rel; Lines = $lineCount }
        } elseif ($lineCount -gt $warnSrcLines) {
            Write-Host ("[verify] WARN: {0} is {1} lines (approaching {2}-line limit)" -f $rel, $lineCount, $maxSrcLines)
        }
        $bytes = [System.IO.File]::ReadAllBytes($sf.FullName)
        if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
            $bomSrc += $rel
        }
    }
    if ($oversizedSrc.Count -gt 0) {
        foreach ($item in $oversizedSrc) {
            Write-Host ("[verify] src line limit exceeded (> {0} lines): {1} ({2} lines)" -f $maxSrcLines, $item.Rel, $item.Lines)
        }
        exit 1
    }
    if ($bomSrc.Count -gt 0) {
        foreach ($rel in $bomSrc) {
            Write-Host "[verify] UTF-8 BOM detected in src/ file (must be UTF-8 without BOM): $rel"
        }
        exit 1
    }

    # 3. Check scripts/*.ps1 encoding (ASCII or UTF-8 with BOM for Windows PowerShell 5.1 safety)
    $psScripts = Get-ChildItem -Path (Join-Path $RepoRoot "scripts") -File -Filter *.ps1 -ErrorAction SilentlyContinue
    foreach ($ps in $psScripts) {
        $bytes = [System.IO.File]::ReadAllBytes($ps.FullName)
        $hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
        $hasNonAscii = ($bytes | Where-Object { $_ -ge 0x80 } | Select-Object -First 1) -ne $null
        if ($hasNonAscii -and -not $hasBom) {
            $rel = $ps.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/')
            Write-Host "[verify] scripts/*.ps1 with non-ASCII chars must be UTF-8 with BOM (or ASCII-only): $rel"
            exit 1
        }
    }

    # 4. Check .agents/hooks.json & guard.js syntax
    $hooksJsonPath = Join-Path $RepoRoot ".agents\hooks.json"
    if (Test-Path $hooksJsonPath) {
        try {
            $null = [System.IO.File]::ReadAllText($hooksJsonPath) | ConvertFrom-Json
        } catch {
            Write-Host "[verify] Invalid JSON in .agents/hooks.json: $($_.Exception.Message)"
            exit 1
        }
    }
    $guardJsPath = Join-Path $RepoRoot ".agents\hooks\guard.js"
    if (Test-Path $guardJsPath) {
        $nodeCmd = Get-Command node -ErrorAction SilentlyContinue
        if ($nodeCmd) {
            & $nodeCmd.Source --check $guardJsPath
            if ($LASTEXITCODE -ne 0) {
                Write-Host "[verify] Syntax error in .agents/hooks/guard.js"
                exit 1
            }
        }
    }

    # 5. Check 15KB (15360 bytes) limit on project Markdown files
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
