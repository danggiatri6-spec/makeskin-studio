[CmdletBinding()]
param(
    [string]$RepositoryRoot = (Split-Path -Parent $PSScriptRoot),
    [string]$SourceRef = 'master',
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$sourceUrl = 'https://github.com/makehumancommunity/mpfb2.git'
$tempRoot = Join-Path $env:TEMP ('MakeSkinStudio-MPFB2-Shape-' + [guid]::NewGuid().ToString('N'))
$checkout = Join-Path $tempRoot 'checkout'
$destination = Join-Path $RepositoryRoot 'assets/makehuman/mpfb2/targets'
$licenseDestination = Join-Path $RepositoryRoot 'assets/makehuman/licenses/MPFB2-LICENSE.ASSETS.md'

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw 'Git is required to fetch the MPFB2 shape target tree.'
}
if ((Test-Path $destination) -and -not $Force) {
    throw "Destination already exists: $destination. Use -Force to replace it."
}

New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null
try {
    git clone --filter=blob:none --no-checkout --depth 1 --branch $SourceRef $sourceUrl $checkout
    if ($LASTEXITCODE -ne 0) { throw 'Could not clone MPFB2 repository.' }
    # Non-cone mode is required because the asset license is a root-level file,
    # while the target library is a nested directory.
    git -C $checkout sparse-checkout init --no-cone
    if ($LASTEXITCODE -ne 0) { throw 'Could not initialize sparse checkout.' }
    git -C $checkout sparse-checkout set '/src/mpfb/data/targets/' '/LICENSE.ASSETS.md'
    if ($LASTEXITCODE -ne 0) { throw 'Could not select MPFB2 target data and asset license.' }
    git -C $checkout checkout $SourceRef
    if ($LASTEXITCODE -ne 0) { throw 'Could not check out MPFB2 target data.' }

    $sourceTargets = Join-Path $checkout 'src/mpfb/data/targets'
    if (-not (Test-Path (Join-Path $sourceTargets 'target.json')) -or
        -not (Test-Path (Join-Path $sourceTargets 'macrodetails/macro.json'))) {
        throw 'MPFB2 target metadata is incomplete; refusing to stage a partial Shape library.'
    }

    if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
    Copy-Item -Recurse -Force $sourceTargets $destination

    $licenseSource = Join-Path $checkout 'LICENSE.ASSETS.md'
    if (Test-Path $licenseSource) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $licenseDestination) | Out-Null
        Copy-Item -Force $licenseSource $licenseDestination
    } else {
        throw 'MPFB2 asset license file is missing; copied assets must not be distributed without it.'
    }

    $targets = @(Get-ChildItem -Path $destination -Recurse -File -Include '*.target','*.target.gz')
    $images = @(Get-ChildItem -Path (Join-Path $destination '_images') -File -ErrorAction SilentlyContinue)
    $metadata = Get-Item (Join-Path $destination 'target.json')
    $macro = Get-Item (Join-Path $destination 'macrodetails/macro.json')
    $report = [ordered]@{
        provider = 'MakeHuman Community / MPFB2'
        source = $sourceUrl
        sourceRef = $SourceRef
        sourceCommit = (git -C $checkout rev-parse HEAD).Trim()
        licenseFile = 'assets/makehuman/licenses/MPFB2-LICENSE.ASSETS.md'
        targetFiles = $targets.Count
        exampleImages = $images.Count
        targetMetadata = 'target.json'
        macroMetadata = 'macrodetails/macro.json'
        stagedAtUtc = [DateTime]::UtcNow.ToString('o')
    }
    $reportPath = Join-Path $destination 'makeskin-import-manifest.json'
    $report | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 $reportPath
    Write-Host "MPFB2 Shape assets staged: $($targets.Count) targets, $($images.Count) illustrations."
    Write-Host "Destination: $destination"
} finally {
    if (Test-Path $tempRoot) { Remove-Item -Recurse -Force $tempRoot -ErrorAction SilentlyContinue }
}