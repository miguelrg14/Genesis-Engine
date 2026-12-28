# Copyright (c) 2026 Miguel Rodriguez Gallego
# This code is released under the MIT License.
#
# A release of the local Release build in a folder, to try installing it without publishing
# anything: the zip, and releases.json as the GitHub API answers, with file names as addresses.
#   tools/make_test_release.ps1 -Out <folder> [-Binaries binaries/Release]

param
(
    [Parameter(Mandatory)] [string] $Out,
    [string] $Binaries
)

$ErrorActionPreference = 'Stop'

# Windows PowerShell 5.1 has no $PSScriptRoot yet in the defaults of the parameters.
if (-not $Binaries) { $Binaries = "$PSScriptRoot/../binaries/Release" }

$zip     = Get-Item -LiteralPath (& "$PSScriptRoot/package.ps1" -Out $Out -Binaries $Binaries -Commit 'local')
$version = (Get-Item -LiteralPath (Join-Path $Binaries 'Genesis_Engine.exe')).VersionInfo.ProductVersion
$hash    = (Get-FileHash -LiteralPath $zip.FullName -Algorithm SHA256).Hash.ToLower()

$release = [ordered]@{
    tag_name     = "v$version"
    name         = "Genesis Engine $version"
    draft        = $false
    prerelease   = $version.Contains('-')
    published_at = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
    body         = 'A local build, for testing.'
    html_url     = ''
    assets       = @([ordered]@{ name = $zip.Name; size = $zip.Length; digest = "sha256:$hash"; browser_download_url = $zip.Name })
}

[IO.File]::WriteAllText((Join-Path $zip.DirectoryName 'releases.json'), (ConvertTo-Json -InputObject @($release) -Depth 5))

Write-Output "Test release $version in $($zip.DirectoryName)"
