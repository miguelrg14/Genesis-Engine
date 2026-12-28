# Copyright (c) 2026 Miguel Rodriguez Gallego
# This code is released under the MIT License.
#
# Packs a Release build in the zip that is published, with its version.json.
#   tools/package.ps1 -Out <folder> [-Binaries binaries/Release] [-Commit abc1234]

param
(
    [Parameter(Mandatory)] [string] $Out,
    [string] $Binaries,
    [string] $Commit   = ''
)

$ErrorActionPreference = 'Stop'

# Windows PowerShell 5.1 has no $PSScriptRoot yet in the defaults of the parameters.
if (-not $Binaries) { $Binaries = "$PSScriptRoot/../binaries/Release" }

$name  = 'Genesis_Engine-windows-x64'
$root  = Resolve-Path "$PSScriptRoot/.."
$stage = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid())
$into  = Join-Path $stage $name

New-Item -ItemType Directory -Force $into, $Out | Out-Null

foreach ($file in 'Genesis_Engine.exe', 'SDL2.dll', 'project.json', 'assets', 'templates', 'licenses', 'csharp')
{
    Copy-Item -LiteralPath (Join-Path $Binaries $file) -Destination $into -Recurse
}

Copy-Item -LiteralPath "$root/README.md", "$root/LICENSE" -Destination $into

# The version is the one the program says it has.
$version = (Get-Item -LiteralPath (Join-Path $into 'Genesis_Engine.exe')).VersionInfo.ProductVersion
$about   = [ordered]@{ version = $version; commit = $Commit; date = (Get-Date -Format 'yyyy-MM-dd') }

[IO.File]::WriteAllText((Join-Path $into 'version.json'), (ConvertTo-Json $about))

$zip = Join-Path (Resolve-Path -LiteralPath $Out).ProviderPath "$name.zip"

Compress-Archive -LiteralPath $into -DestinationPath $zip -Force
Remove-Item -LiteralPath $stage -Recurse -Force

Write-Output $zip
