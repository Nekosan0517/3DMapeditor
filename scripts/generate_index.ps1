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
    if ($bytes.Length -eq 0) {
        return ,@()
    }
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
    # Strip a single trailing newline to match [System.IO.File]::ReadAllLines()
    $trimmed = $text -replace "`r?`n$", ""
    if ($trimmed.Length -eq 0) {
        return ,@("")
    }
    return ,@($trimmed -split "`r?`n")
}

function Strip-CommentsAndStrings {
    param([string]$Line, [ref]$InBlockComment)
    $sb = New-Object System.Text.StringBuilder
    $len = $Line.Length
    $i = 0
    $inStr = $false
    $inChr = $false

    while ($i -lt $len) {
        $ch = $Line[$i]
        $next = if ($i + 1 -lt $len) { $Line[$i + 1] } else { [char]0 }

        if ($InBlockComment.Value) {
            if ($ch -eq '*' -and $next -eq '/') {
                $InBlockComment.Value = $false
                $i += 2
            } else {
                $i++
            }
            continue
        }

        if ($inStr) {
            if ($ch -eq '\' -and $i + 1 -lt $len) { $i += 2; continue }
            if ($ch -eq '"') { $inStr = $false }
            $i++
            continue
        }

        if ($inChr) {
            if ($ch -eq '\' -and $i + 1 -lt $len) { $i += 2; continue }
            if ($ch -eq "'") { $inChr = $false }
            $i++
            continue
        }

        if ($ch -eq '/' -and $next -eq '/') {
            break
        }
        if ($ch -eq '/' -and $next -eq '*') {
            $InBlockComment.Value = $true
            $i += 2
            continue
        }
        if ($ch -eq '"') {
            $inStr = $true
            $i++
            continue
        }
        if ($ch -eq "'") {
            $inChr = $true
            $i++
            continue
        }

        [void]$sb.Append($ch)
        $i++
    }
    return $sb.ToString()
}

function Get-FileDomain {
    param([string]$RelPath)
    $leaf = [System.IO.Path]::GetFileName($RelPath)
    if ($leaf -match '^(VoxelEditor|ImGuiManager|ImGuiWidgets|EditorWorkspace|EditorInputState|EditorPanelSections|EditorHudOverlay|WorkspaceUI|BlockEditorUI|BlockEditorSession)') { return "editor" }
    if ($leaf -match '^(VoxelMap|VoxelTypes|VoxelBounds|VoxelFootprint|VoxelTransform|VoxelHistory|VoxelOperations|VoxelSelection|BlockRegistry|BlockNameValidator|MapJsonSerializer|JsonFileIO|UserBlockManager|UserBlockScanner|VoxelBlockAsset|VoxelBlockMeshBuilder|PathUtils|VoxelOrientation)') { return "voxel_core" }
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
$reAttr      = '^(?:\s*\[\[[^\]]+\]\]\s*)*'
$reType      = '^\s*(?:class|struct|enum(?:\s+class)?)\s+([A-Za-z_][A-Za-z0-9_]*)\b(?!\s*;)'
$reCppFunc   = '^\s*(?:(?:\[\[[^\]]+\]\]|inline|static|virtual|constexpr|consteval|explicit)\s+)*(?:const\s+|volatile\s+|unsigned\s+|signed\s+|typename\s+|struct\s+|class\s+)*(?:[A-Za-z_][\w:<>~*&\s,]*?[\s*&>])([A-Za-z_~][A-Za-z0-9_]*(?:::[A-Za-z_~][A-Za-z0-9_]*)*)\s*\('
$reCtorDtor  = '^\s*(?:(?:\[\[[^\]]+\]\]|inline|constexpr|explicit)\s+)*([A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*)::(~?[A-Za-z_][A-Za-z0-9_]*)\s*\('
$reSkipCtrl  = '^\s*(if|for|while|switch|catch|return|else|case|do|using|typedef|friend|template|static_assert|co_return|co_yield|delete|new)\b'

function Extract-FileSymbols {
    param([System.IO.FileInfo]$FileObj, [string[]]$Lines)

    $lineCount = $Lines.Count
    $isHeader = $FileObj.Extension -in @('.h', '.hpp')
    $trackHeaderSections = $isHeader -and ($lineCount -gt 80)

    $rawSymbols = New-Object System.Collections.ArrayList
    $nsStack = New-Object System.Collections.ArrayList
    $braceDepth = 0
    $inBlockComment = $false
    $pendingNs = $null

    # Track current class/struct in large headers to attach [pub:L, priv:L] hints
    $activeHeaderTypeIdx = -1
    $activeHeaderTypeDepth = -1
    $activeHeaderSections = New-Object System.Collections.ArrayList

    for ($i = 0; $i -lt $lineCount; $i++) {
        $lineNo = $i + 1
        $line = $Lines[$i]
        $code = Strip-CommentsAndStrings $line ([ref]$inBlockComment)
        $trimmed = $code.Trim()

        $openCount = ([regex]::Matches($code, '\{')).Count
        $closeCount = ([regex]::Matches($code, '\}')).Count
        $depthBefore = $braceDepth

        # Detect namespace open (named or anonymous)
        $matchedNs = $false
        if ($trimmed -match '^namespace\s+([A-Za-z_][A-Za-z0-9_:]*)\s*(\{)?') {
            $nsPart = $Matches[1]
            $hasBrace = -not [string]::IsNullOrEmpty($Matches[2])
            if ($isHeader -and $nsPart -ne "Core3D") {
                [void]$rawSymbols.Add("ns ${nsPart}:${lineNo}")
            }
            if ($hasBrace) {
                [void]$nsStack.Add(@{ Name = $nsPart; IsAnon = $false; OpenDepth = $depthBefore + 1 })
            } else {
                $pendingNs = @{ Name = $nsPart; IsAnon = $false }
            }
            $matchedNs = $true
        } elseif ($trimmed -match '^namespace\s*(\{)?\s*$') {
            $hasBrace = -not [string]::IsNullOrEmpty($Matches[1])
            if ($hasBrace) {
                [void]$nsStack.Add(@{ Name = ""; IsAnon = $true; OpenDepth = $depthBefore + 1 })
            } else {
                $pendingNs = @{ Name = ""; IsAnon = $true }
            }
            $matchedNs = $true
        } elseif ($pendingNs -and $openCount -gt 0) {
            [void]$nsStack.Add(@{ Name = $pendingNs.Name; IsAnon = $pendingNs.IsAnon; OpenDepth = $depthBefore + 1 })
            $pendingNs = $null
        }

        $isTopLevel = ($depthBefore -eq $nsStack.Count)
        $inAnonNs = $false
        $namedNsParts = @()
        foreach ($nsItem in $nsStack) {
            if ($nsItem.IsAnon) {
                $inAnonNs = $true
            } elseif (-not [string]::IsNullOrEmpty($nsItem.Name)) {
                $namedNsParts += $nsItem.Name
            }
        }
        $currentNs = $namedNsParts -join '::'

        # Track public/protected/private inside large header types
        if ($trackHeaderSections -and $activeHeaderTypeIdx -ge 0 -and $depthBefore -eq $activeHeaderTypeDepth) {
            if ($trimmed -match '^(public|protected|private)\s*:') {
                $acc = $Matches[1]
                $shortAcc = switch ($acc) {
                    "public"    { "pub" }
                    "protected" { "prot" }
                    "private"   { "priv" }
                }
                [void]$activeHeaderSections.Add("${shortAcc}:${lineNo}")
            }
        }

        if (-not $matchedNs -and $isTopLevel -and -not [string]::IsNullOrWhiteSpace($trimmed)) {
            if ($trimmed -match $reType) {
                $typeName = $Matches[1]
                $kind = if ($trimmed -match '^enum\b') { 'enum' } elseif ($trimmed -match '^struct\b') { 'struct' } else { 'class' }
                $symIdx = $rawSymbols.Add("$kind ${typeName}:${lineNo}")
                if ($trackHeaderSections -and ($kind -eq 'class' -or $kind -eq 'struct')) {
                    $activeHeaderTypeIdx = $symIdx
                    $activeHeaderTypeDepth = $depthBefore + 1
                    $activeHeaderSections.Clear()
                }
            } elseif (-not $isHeader) {
                if ($trimmed -notmatch '^[:,\.#]' -and $trimmed -notmatch $reSkipCtrl -and $trimmed -notmatch '^[^\(]+=' ) {
                    $funcName = $null
                    if ($trimmed -match $reCtorDtor) {
                        $clsPath = $Matches[1]
                        $mem = $Matches[2]
                        $lastCls = ($clsPath -split '::')[-1]
                        if ($mem -eq $lastCls -or $mem -eq "~$lastCls") {
                            $funcName = "${clsPath}::${mem}"
                        }
                    }
                    if (-not $funcName -and $trimmed -match $reCppFunc) {
                        $cand = $Matches[1]
                        if ($cand -notin @('if','for','while','switch','catch','return','sizeof','alignof','decltype','static_cast','reinterpret_cast','const_cast','dynamic_cast')) {
                            $funcName = $cand
                        }
                    }

                    if ($funcName) {
                        # Confirm this is a function definition (has '{' before ';' on this line or within lookahead)
                        $isDef = $false
                        $braceIdx = $trimmed.IndexOf('{')
                        $semiIdx = $trimmed.IndexOf(';')
                        if ($braceIdx -ge 0 -and ($semiIdx -lt 0 -or $braceIdx -lt $semiIdx)) {
                            $isDef = $true
                        } elseif ($semiIdx -lt 0) {
                            $maxLookahead = [Math]::Min($lineCount - 1, $i + 15)
                            $tmpBlock = $false
                            for ($k = $i + 1; $k -le $maxLookahead; $k++) {
                                $peek = (Strip-CommentsAndStrings $Lines[$k] ([ref]$tmpBlock)).Trim()
                                if ([string]::IsNullOrWhiteSpace($peek)) { continue }
                                $pb = $peek.IndexOf('{')
                                $ps = $peek.IndexOf(';')
                                if ($pb -ge 0 -and ($ps -lt 0 -or $pb -lt $ps)) {
                                    $isDef = $true
                                    break
                                }
                                if ($peek.StartsWith(':') -and $ps -lt 0) {
                                    $isDef = $true
                                    break
                                }
                                if ($ps -ge 0) {
                                    break
                                }
                            }
                        }

                        if ($isDef) {
                            if ($inAnonNs -and $funcName -notmatch '::') {
                                [void]$rawSymbols.Add("${funcName}(anon):${lineNo}")
                            } else {
                                if ($currentNs -and $funcName -notmatch '::' -and $funcName -ne 'WinMain') {
                                    $funcName = "${currentNs}::${funcName}"
                                }
                                [void]$rawSymbols.Add("${funcName}:${lineNo}")
                            }
                        }
                    }
                }
            } else {
                # Header top-level functions (inline/constexpr or free function declarations)
                if ($trimmed -notmatch '^[:,\.#]' -and $trimmed -notmatch $reSkipCtrl -and $trimmed -notmatch '^[^\(]+=') {
                    if ($trimmed -match $reCppFunc) {
                        $hdrFunc = $Matches[1]
                        if ($hdrFunc -notin @('if','for','while','switch','catch','return','sizeof','alignof','decltype')) {
                            [void]$rawSymbols.Add("${hdrFunc}:${lineNo}")
                        }
                    }
                }
            }
        }

        # Update brace depth and pop closed scopes/namespaces
        $braceDepth = [Math]::Max(0, $braceDepth + $openCount - $closeCount)

        if ($activeHeaderTypeIdx -ge 0 -and $closeCount -gt 0 -and $braceDepth -lt $activeHeaderTypeDepth) {
            if ($activeHeaderSections.Count -gt 0) {
                $rawSymbols[$activeHeaderTypeIdx] = $rawSymbols[$activeHeaderTypeIdx] + " (" + ($activeHeaderSections -join ", ") + ")"
            }
            $activeHeaderTypeIdx = -1
            $activeHeaderTypeDepth = -1
            $activeHeaderSections.Clear()
        }

        while ($nsStack.Count -gt 0 -and $braceDepth -lt $nsStack[$nsStack.Count - 1].OpenDepth) {
            $nsStack.RemoveAt($nsStack.Count - 1)
        }
    }

    # Compress dominant prefix (supports multi-level prefixes like Core3D::VoxelEditorUI::)
    $prefixCounts = @{}
    foreach ($s in $rawSymbols) {
        if ($s -match '^([A-Za-z_][A-Za-z0-9_:]*(?:::[A-Za-z_][A-Za-z0-9_]*)*)::([^:]+):(\d+)$') {
            $pfx = $Matches[1]
            if (-not $prefixCounts.ContainsKey($pfx)) { $prefixCounts[$pfx] = 0 }
            $prefixCounts[$pfx]++
        }
    }
    $dominantPrefix = $null
    $bestCount = 1
    foreach ($kv in ($prefixCounts.GetEnumerator() | Sort-Object Name)) {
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

    $expectedFiles[$domAbsPath] = $dsb.ToString().Replace("`r`n", "`n")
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

$expectedFiles[$OutputPath] = $sb.ToString().Replace("`r`n", "`n")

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
