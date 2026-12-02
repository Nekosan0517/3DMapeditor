<#
.SYNOPSIS
    Parse C++ headers/sources under src/ and generate compact, split symbol indexes:
    docs/SYMBOL_INDEX.md (summary/routing) + docs/index/*.md (per-domain symbols).
.EXAMPLE
    .\scripts\generate_index.ps1
    .\scripts\generate_index.ps1 -Check
#>

[CmdletBinding()]
param(
    [string]$RootDir = "",
    [string]$OutputPath = "",
    [switch]$Check
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($RootDir)) {
    $RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
}

if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $RootDir "docs\SYMBOL_INDEX.md"
}

$docsDir = Split-Path -Parent $OutputPath
$indexSubDir = Join-Path $docsDir "index"
$srcDir = Join-Path $RootDir "src"
if (-not (Test-Path $srcDir)) {
    throw "src directory not found: $srcDir"
}

function Read-LinesAutoEncoding {
    param([string]$FilePath)
    $bytes = [System.IO.File]::ReadAllBytes($FilePath)
    try {
        $utf8Strict = New-Object System.Text.UTF8Encoding($false, $true)
        $text = $utf8Strict.GetString($bytes)
        if ($text.Length -gt 0 -and $text[0] -eq [char]0xFEFF) {
            $text = $text.Substring(1)
        }
    } catch {
        $sjis = [System.Text.Encoding]::GetEncoding(932)
        $text = $sjis.GetString($bytes)
    }
    return $text -split "`r?`n"
}

function Get-FileDomain {
    param([string]$RelPath)
    $leaf = [System.IO.Path]::GetFileName($RelPath)
    if ($leaf -match '^(VoxelEditor|ImGuiManager)') { return "editor" }
    if ($leaf -match '^(VoxelMap|VoxelTypes|VoxelHistory|VoxelOperations|VoxelSelection|BlockRegistry|MapJsonSerializer)') { return "voxel_core" }
    return "rendering_app"
}

$domainMeta = @(
    @{ Key = "editor";        Title = "Editor & UI";         File = "index/editor.md" },
    @{ Key = "voxel_core";    Title = "Voxel Core & Data";   File = "index/voxel_core.md" },
    @{ Key = "rendering_app"; Title = "Rendering & App";     File = "index/rendering_app.md" }
)

$moduleOrder = @("app", "core3d")
$allFiles = Get-ChildItem -Path $srcDir -Recurse -File -Include *.h,*.hpp,*.cpp,*.c | Sort-Object FullName

$grouped = @{}
$linesCache = @{}
$domainFiles = @{ editor = @(); voxel_core = @(); rendering_app = @() }

foreach ($f in $allFiles) {
    $rel = $f.FullName.Substring($RootDir.Length + 1).Replace('\', '/')
    $parts = $rel.Split('/')
    $mod = if ($parts.Length -ge 3) { $parts[1] } else { "root" }
    if (-not $grouped.ContainsKey($mod)) {
        $grouped[$mod] = New-Object System.Collections.ArrayList
    }
    [void]$grouped[$mod].Add($f)
    $linesCache[$f.FullName] = Read-LinesAutoEncoding $f.FullName

    $dom = Get-FileDomain $rel
    $domainFiles[$dom] += [PSCustomObject]@{ File = $f; Rel = $rel; Mod = $mod }
}

$orderedModules = @()
foreach ($m in $moduleOrder) {
    if ($grouped.ContainsKey($m)) { $orderedModules += $m }
}
foreach ($m in ($grouped.Keys | Sort-Object)) {
    if ($orderedModules -notcontains $m) { $orderedModules += $m }
}

# Regex patterns for C++ symbol extraction
$reType     = '^\s*(?:class|struct|enum(?:\s+class)?)\s+([A-Za-z_][A-Za-z0-9_]*)\b(?!\s*;)'
$reCppFunc  = '^\s*(?:inline\s+|static\s+|virtual\s+|constexpr\s+)*(?:[\w:<>~*&]+\s+)+([A-Za-z_~][A-Za-z0-9_]*::[A-Za-z_~][A-Za-z0-9_]*|WinMain|[A-Za-z_][A-Za-z0-9_]*)\s*\([^;]*$'
$reCtorDtor = '^\s*(?:inline\s+|constexpr\s+)*([A-Za-z_][A-Za-z0-9_]*)::(~?[A-Za-z_][A-Za-z0-9_]*)\s*\([^;]*$'
$reSkipCtrl = '^\s*(if|for|while|switch|catch|return|else|case|do)\b'

function Extract-FileSymbols {
    param([System.IO.FileInfo]$FileObj, [string[]]$Lines)

    $lineCount = $Lines.Count
    $isHeader = $FileObj.Extension -in @('.h', '.hpp')
    $rawSymbols = New-Object System.Collections.ArrayList
    $currentNs = ""

    for ($i = 0; $i -lt $lineCount; $i++) {
        $lineNo = $i + 1
        $line = $Lines[$i]

        if ($line -match '^namespace\s+([A-Za-z_][A-Za-z0-9_:]*)\s*\{?') {
            $nsPart = $Matches[1]
            $currentNs = if ($currentNs) { "$currentNs::$nsPart" } else { $nsPart }
            if ($isHeader -and $nsPart -ne "Core3D") {
                [void]$rawSymbols.Add("ns $nsPart`:$lineNo")
            }
            continue
        }
        if ($line -match '^\}\s*//\s*namespace\s+([A-Za-z_][A-Za-z0-9_:]*)') {
            $closingNs = $Matches[1]
            if ($currentNs -eq $closingNs) {
                $currentNs = ""
            } elseif ($currentNs.EndsWith("::$closingNs")) {
                $currentNs = $currentNs.Substring(0, $currentNs.Length - $closingNs.Length - 2)
            }
            continue
        }

        if ($line -match $reType) {
            $typeName = $Matches[1]
            $kind = if ($line -match '^\s*enum') { 'enum' } elseif ($line -match '^\s*struct') { 'struct' } else { 'class' }
            [void]$rawSymbols.Add("$kind $typeName`:$lineNo")
            continue
        }

        if (-not $isHeader) {
            if ($line -notmatch '^\s*[:,\.]' -and $line -notmatch $reSkipCtrl) {
                $funcName = $null
                if ($line -match $reCtorDtor) {
                    $cls = $Matches[1]
                    $mem = $Matches[2]
                    if ($mem -eq $cls -or $mem -eq "~$cls") {
                        $funcName = "${cls}::${mem}"
                    }
                }
                if (-not $funcName -and $line -match $reCppFunc) {
                    $funcName = $Matches[1]
                }

                if ($funcName) {
                    $trimmed = $line.Trim()
                    $isDef = $trimmed.EndsWith('{') -or ($trimmed -match '\)\s*(const\s*)?(noexcept\s*)?\{')
                    if (-not $isDef) {
                        $maxLookahead = [Math]::Min($lineCount - 1, $i + 15)
                        for ($k = $i + 1; $k -le $maxLookahead; $k++) {
                            $peek = $Lines[$k].Trim()
                            if ([string]::IsNullOrWhiteSpace($peek) -or $peek.StartsWith('//')) { continue }
                            if ($peek.Contains(';')) { break }
                            if ($peek.EndsWith('{') -or $peek.StartsWith('{') -or $peek.StartsWith(':')) {
                                $isDef = $true
                                break
                            }
                        }
                    }
                    if ($isDef) {
                        if ($currentNs -and $funcName -notmatch '::' -and $funcName -ne 'WinMain') {
                            $funcName = "$currentNs::$funcName"
                        }
                        [void]$rawSymbols.Add("${funcName}:${lineNo}")
                    }
                }
            }
        } else {
            if ($line -match '^\s*inline\s+(?:const\s+)?[\w:<>~*&]+\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(') {
                $inlineName = $Matches[1]
                [void]$rawSymbols.Add("${inlineName}:${lineNo}")
            }
        }
    }

    # Compress dominant Class:: prefix within the file (e.g. VoxelEditor3D::)
    $prefixCounts = @{}
    foreach ($s in $rawSymbols) {
        if ($s -match '^([A-Za-z_][A-Za-z0-9_]*)::') {
            $pfx = $Matches[1]
            if (-not $prefixCounts.ContainsKey($pfx)) { $prefixCounts[$pfx] = 0 }
            $prefixCounts[$pfx]++
        }
    }
    $dominantPrefix = $null
    $bestCount = 2
    foreach ($kv in $prefixCounts.GetEnumerator()) {
        if ($kv.Value -gt $bestCount) {
            $bestCount = $kv.Value
            $dominantPrefix = $kv.Key
        }
    }

    $compactSymbols = New-Object System.Collections.ArrayList
    foreach ($s in $rawSymbols) {
        if ($dominantPrefix -and $s.StartsWith("${dominantPrefix}::")) {
            [void]$compactSymbols.Add($s.Substring($dominantPrefix.Length + 2))
        } else {
            [void]$compactSymbols.Add($s)
        }
    }

    return [PSCustomObject]@{
        LineCount = $lineCount
        Prefix    = $dominantPrefix
        Symbols   = $compactSymbols
    }
}

# Build split domain index contents + collect routing rows
$expectedFiles = @{}
$routingRows = New-Object System.Collections.ArrayList

foreach ($dm in $domainMeta) {
    $domKey = $dm.Key
    $domRelPath = "docs/" + $dm.File
    $domAbsPath = Join-Path $docsDir $dm.File.Replace('/', '\')

    $dsb = New-Object System.Text.StringBuilder
    [void]$dsb.AppendLine("# Symbol Index: $($dm.Title)")
    [void]$dsb.AppendLine("")
    [void]$dsb.AppendLine("> Auto-generated by ``scripts/generate_index.ps1``. Format: ``Symbol:Line``. Parent: [``SYMBOL_INDEX.md``](../SYMBOL_INDEX.md)")
    [void]$dsb.AppendLine("")

    $entries = $domainFiles[$domKey] | Sort-Object Rel
    foreach ($ent in $entries) {
        $info = Extract-FileSymbols $ent.File $linesCache[$ent.File.FullName]
        $pfxTag = if ($info.Prefix) { " [$($info.Prefix)::]" } else { "" }
        [void]$dsb.AppendLine("### ``$($ent.Rel)`` ($($info.LineCount)L)$pfxTag")
        if ($info.Symbols.Count -gt 0) {
            [void]$dsb.AppendLine(($info.Symbols -join ", "))
        }
        [void]$dsb.AppendLine("")

        [void]$routingRows.Add([PSCustomObject]@{
            Rel     = $ent.Rel
            Lines   = $info.LineCount
            SymCnt  = $info.Symbols.Count
            DomFile = $dm.File
        })
    }

    $expectedFiles[$domAbsPath] = $dsb.ToString()
}

# Build master routing index (docs/SYMBOL_INDEX.md)
$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("# Symbol Index (Router)")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("> Generated by ``scripts/generate_index.ps1``. Read target ``docs/index/*.md`` for ``Lxx`` before ``read_file``.")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("## Module Summary")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("| Module | Files | Total Lines |")
[void]$sb.AppendLine("|--------|------:|------------:|")
$grandFiles = 0
$grandLines = 0
foreach ($mod in $orderedModules) {
    $files = $grouped[$mod]
    $modLines = 0
    foreach ($f in $files) {
        $modLines += $linesCache[$f.FullName].Count
    }
    $grandFiles += $files.Count
    $grandLines += $modLines
    [void]$sb.AppendLine("| ``src/$mod/`` | $($files.Count) | $modLines |")
}
[void]$sb.AppendLine("| **Total** | **$grandFiles** | **$grandLines** |")
[void]$sb.AppendLine("")

[void]$sb.AppendLine("## Split Indexes")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("| Domain | File | Files |")
[void]$sb.AppendLine("|--------|------|------:|")
foreach ($dm in $domainMeta) {
    $cnt = $domainFiles[$dm.Key].Count
    [void]$sb.AppendLine("| $($dm.Title) | [``$($dm.File)``]($($dm.File)) | $cnt |")
}
[void]$sb.AppendLine("")

[void]$sb.AppendLine("## File Map")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("| File | Lines | Index |")
[void]$sb.AppendLine("|------|------:|-------|")
foreach ($row in ($routingRows | Sort-Object Rel)) {
    [void]$sb.AppendLine("| ``$($row.Rel)`` | $($row.Lines) | [``$($row.DomFile)``]($($row.DomFile)) |")
}
[void]$sb.AppendLine("")

$expectedFiles[$OutputPath] = $sb.ToString()

if ($Check) {
    $stale = @()
    foreach ($kv in $expectedFiles.GetEnumerator()) {
        $cur = if (Test-Path $kv.Key) { [System.IO.File]::ReadAllText($kv.Key) } else { "" }
        if ($cur.Replace("`r`n", "`n") -ne $kv.Value.Replace("`r`n", "`n")) {
            $stale += $kv.Key
        }
    }
    if (Test-Path $indexSubDir) {
        $existingSub = Get-ChildItem -Path $indexSubDir -File -Filter *.md
        foreach ($ef in $existingSub) {
            if (-not $expectedFiles.ContainsKey($ef.FullName)) {
                $stale += $ef.FullName
            }
        }
    }
    if ($stale.Count -eq 0) {
        Write-Output "Up-to-date: $OutputPath (+ split indexes)"
        exit 0
    }
    Write-Output "STALE index files: $($stale -join ', ') (run .\scripts\generate_index.ps1)"
    exit 1
}

if (-not (Test-Path $docsDir)) {
    New-Item -ItemType Directory -Path $docsDir -Force | Out-Null
}
if (-not (Test-Path $indexSubDir)) {
    New-Item -ItemType Directory -Path $indexSubDir -Force | Out-Null
}

# Remove obsolete split files if any
Get-ChildItem -Path $indexSubDir -File -Filter *.md -ErrorAction SilentlyContinue | ForEach-Object {
    if (-not $expectedFiles.ContainsKey($_.FullName)) {
        Remove-Item $_.FullName -Force
    }
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
foreach ($kv in $expectedFiles.GetEnumerator()) {
    [System.IO.File]::WriteAllText($kv.Key, $kv.Value, $utf8NoBom)
}
Write-Output "Generated: $OutputPath + $($domainMeta.Count) split indexes ($grandFiles files, $grandLines total lines indexed)"
