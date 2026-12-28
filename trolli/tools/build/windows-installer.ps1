# Builds the setup of Trolli Slicer: windows-installer.ps1 -Source <program folder> -Version 0.5.3 -Output <setup.exe> -Icon <file.ico>
param([Parameter(Mandatory)][string]$Source, [Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][string]$Output, [Parameter(Mandatory)][string]$Icon)
$ErrorActionPreference = 'Stop'
$nsis = @("${env:ProgramFiles(x86)}\NSIS\makensis.exe", "$env:ProgramFiles\NSIS\makensis.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $nsis) { throw 'NSIS is not installed' }
$Source = (Resolve-Path $Source).Path
$list = Join-Path $env:TEMP "trolli-list-$Version.nsh"
python "$PSScriptRoot\windows-installer-list.py" $Source $list
if ($LASTEXITCODE) { throw 'list' }
$full = [IO.Path]::GetFullPath([IO.Path]::Combine((Get-Location).Path, $Output))
& $nsis /V2 /WX "/DVERSION=$Version" "/DSOURCE=$Source" "/DLIST=$list" "/DOUTPUT=$full" "/DICON=$Icon" "$PSScriptRoot\windows-installer.nsi"
if ($LASTEXITCODE) { throw 'makensis' }
Get-Item $full | Format-Table Name, Length
