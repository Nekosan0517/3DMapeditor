<#
.SYNOPSIS
    Restores the DxLib NuGet package into packages/ (not tracked by git)
    and converts Shift-JIS (CP932) headers to UTF-8 (no BOM) for /utf-8 builds.
.EXAMPLE
    .\scripts\restore_dxlib.ps1
#>
[CmdletBinding()]
param(
    [string]$Version = "3.2.4.3"
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$dest = Join-Path $root "packages\DxLib.vc.$Version"
$includeDir = Join-Path $dest "build\native\include"

if (-not (Test-Path (Join-Path $includeDir "DxLib.h"))) {
    $url = "https://api.nuget.org/v3-flatcontainer/dxlib.vc/$Version/dxlib.vc.$Version.nupkg"
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) "DxLib.vc.$Version.zip"

    Write-Output "Downloading $url ..."
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $url -OutFile $tmp -UseBasicParsing

    New-Item -ItemType Directory -Path $dest -Force | Out-Null
    Expand-Archive -Path $tmp -DestinationPath $dest -Force
    Remove-Item $tmp -Force
    Write-Output "Restored DxLib $Version to $dest"
} else {
    Write-Output "DxLib $Version already present: $dest"
}

# Convert Shift-JIS (CP932) DxLib headers to UTF-8 (no BOM) so MSVC /utf-8 compiles cleanly without C4828
$utf8Strict = New-Object System.Text.UTF8Encoding($false, $true)
$utf8NoBom  = New-Object System.Text.UTF8Encoding($false)
$sjis       = [System.Text.Encoding]::GetEncoding(932)

$converted = 0
Get-ChildItem -Path $includeDir -File -Include *.h,*.hpp -Recurse | ForEach-Object {
    $bytes = [System.IO.File]::ReadAllBytes($_.FullName)
    $isValidUtf8 = $true
    try {
        $null = $utf8Strict.GetString($bytes)
    } catch {
        $isValidUtf8 = $false
    }
    if (-not $isValidUtf8) {
        $text = $sjis.GetString($bytes)
        [System.IO.File]::WriteAllText($_.FullName, $text, $utf8NoBom)
        $converted++
    }
}

if ($converted -gt 0) {
    Write-Output "Converted $converted DxLib header(s) from CP932 to UTF-8 (no BOM)."
} else {
    Write-Output "All DxLib headers are already valid UTF-8."
}
