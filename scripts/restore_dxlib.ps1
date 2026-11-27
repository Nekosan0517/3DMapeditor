<#
.SYNOPSIS
    Restores the DxLib NuGet package into packages/ (not tracked by git).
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

if (Test-Path (Join-Path $dest "build\native\include\DxLib.h")) {
    Write-Output "DxLib $Version already present: $dest"
    exit 0
}

$url = "https://api.nuget.org/v3-flatcontainer/dxlib.vc/$Version/dxlib.vc.$Version.nupkg"
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) "DxLib.vc.$Version.zip"

Write-Output "Downloading $url ..."
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Invoke-WebRequest -Uri $url -OutFile $tmp -UseBasicParsing

New-Item -ItemType Directory -Path $dest -Force | Out-Null
Expand-Archive -Path $tmp -DestinationPath $dest -Force
Remove-Item $tmp -Force
Write-Output "Restored DxLib $Version to $dest"
