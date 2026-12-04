param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug",
    [switch]$Rebuild,
    [switch]$Clean,
    [switch]$SkipIndex,
    [switch]$FixIndex
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$origPath = $env:PATH
Push-Location $RepoRoot

try {
    $vsRoot = $null
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $detected = & $vswhere -version "[17.0,18.0)" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if (-not $detected) {
            $detected = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        }
        if ($detected -and (Test-Path $detected)) {
            $vsRoot = $detected.Trim()
        }
    }
    if (-not $vsRoot) {
        $vsRoot = "C:\Program Files\Microsoft Visual Studio\2022\Community"
    }

    $msbuild = Join-Path $vsRoot "MSBuild\Current\Bin\MSBuild.exe"
    if (-not (Test-Path $msbuild)) {
        $cmd = Get-Command msbuild -ErrorAction SilentlyContinue
        if ($cmd) { $msbuild = $cmd.Source } else {
            Write-Error "MSBuild.exe not found at: $msbuild"
            exit 1
        }
    }

    # Ensure git.exe is reachable for vcpkg manifest resolution when git is not in system PATH
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
        $vsGitCmd = Join-Path $vsRoot "Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd"
        if (Test-Path (Join-Path $vsGitCmd "git.exe")) {
            $env:PATH = "$vsGitCmd;$env:PATH"
        }
    }

    $slnPath = Join-Path $RepoRoot "3DMapeditor.sln"
    if (-not (Test-Path $slnPath)) {
        Write-Error "Solution file not found: $slnPath"
        exit 1
    }

    $target = if ($Rebuild) { "Rebuild" } elseif ($Clean) { "Clean;Build" } else { "Build" }
    Write-Host "[verify] Building 3DMapeditor.sln ($Configuration|x64, target=$target)"
    & $msbuild $slnPath "/t:$target" "/p:Configuration=$Configuration" "/p:Platform=x64" "/m" "/nologo" "/v:minimal"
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

    # 1. Check Mapeditor.vcxproj <ClCompile Include="..." /> sync with src/**/*.cpp
    $vcxprojPath = Join-Path $RepoRoot "Mapeditor.vcxproj"
    [xml]$vcxprojXml = [System.IO.File]::ReadAllText($vcxprojPath)
    $listedCpp = @($vcxprojXml.GetElementsByTagName("ClCompile") |
        Where-Object { -not [string]::IsNullOrWhiteSpace($_.GetAttribute("Include")) } |
        ForEach-Object { $_.GetAttribute("Include").Replace('\', '/') } |
        Sort-Object -Unique)
    $actualCpp = @(Get-ChildItem -Path (Join-Path $RepoRoot "src") -Recurse -File -Filter *.cpp |
        ForEach-Object { $_.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/') } |
        Sort-Object)
    $cppDiff = Compare-Object -ReferenceObject $listedCpp -DifferenceObject $actualCpp
    if ($cppDiff) {
        foreach ($d in $cppDiff) {
            if ($d.SideIndicator -eq "=>") {
                Write-Host "[verify] Unregistered .cpp not in Mapeditor.vcxproj: $($d.InputObject)"
            } else {
                Write-Host "[verify] Missing .cpp listed in Mapeditor.vcxproj: $($d.InputObject)"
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
    $env:PATH = $origPath
    Pop-Location
}
