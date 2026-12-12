[CmdletBinding()]
param(
    [string]$RepositoryRoot = (Split-Path -Parent $PSScriptRoot),
    [string]$SourceRef = 'master',
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$sourceUrl = 'https://github.com/makehumancommunity/mpfb2.git'
$tempRoot = Join-Path $env:TEMP ('MakeSkinStudio-MPFB2-Assets-' + [guid]::NewGuid().ToString('N'))
$checkout = Join-Path $tempRoot 'checkout'
$sourceData = Join-Path $checkout 'src/mpfb/data'
$destination = Join-Path $RepositoryRoot 'assets/makehuman/mpfb2'
$licenseDestination = Join-Path $RepositoryRoot 'assets/makehuman/licenses/MPFB2-LICENSE.ASSETS.md'

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw 'Git is required to fetch the MPFB2 data library.'
}
if ((Test-Path $destination) -and -not $Force) {
    throw "Destination already exists: $destination. Use -Force to replace it."
}

New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null
try {
    git clone --filter=blob:none --no-checkout --depth 1 --branch $SourceRef $sourceUrl $checkout
    if ($LASTEXITCODE -ne 0) { throw 'Could not clone MPFB2 repository.' }

    # Import the complete data directory, not only targets. This includes the
    # basemesh, rig definitions/weights, pose presets, node-tree JSON,
    # mesh metadata, settings, expressions, target library and illustrations.
    git -C $checkout sparse-checkout init --no-cone
    if ($LASTEXITCODE -ne 0) { throw 'Could not initialize sparse checkout.' }
    git -C $checkout sparse-checkout set '/src/mpfb/data/' '/LICENSE.ASSETS.md'
    if ($LASTEXITCODE -ne 0) { throw 'Could not select MPFB2 data and asset license.' }
    git -C $checkout checkout $SourceRef
    if ($LASTEXITCODE -ne 0) { throw 'Could not check out MPFB2 data.' }

    $sourceTargets = Join-Path $sourceData 'targets'
    $sourceBaseMesh = Join-Path $sourceData '3dobjs/base.obj'
    if (-not (Test-Path (Join-Path $sourceTargets 'target.json')) -or
        -not (Test-Path (Join-Path $sourceTargets 'macrodetails/macro.json')) -or
        -not (Test-Path (Join-Path $sourceData 'rigs/standard/rig.default.json')) -or
        -not (Test-Path (Join-Path $sourceData 'node_trees/enhanced_skin.json')) -or
        -not (Test-Path $sourceBaseMesh) -or
        (Get-Item -LiteralPath $sourceBaseMesh).Length -lt 1024) {
        throw 'MPFB2 data library is incomplete: target metadata, macro metadata, rig, node tree and hm08 base mesh are all required.'
    }

    if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
    New-Item -ItemType Directory -Force -Path $destination | Out-Null
    Copy-Item -Path (Join-Path $sourceData '*') -Destination $destination -Recurse -Force

    $licenseSource = Join-Path $checkout 'LICENSE.ASSETS.md'
    if (Test-Path $licenseSource) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $licenseDestination) | Out-Null
        Copy-Item -Force $licenseSource $licenseDestination
    } else {
        throw 'MPFB2 asset license file is missing; copied assets must not be distributed without it.'
    }

    $allFiles = @(Get-ChildItem -LiteralPath $destination -File -Recurse)
    $targets = @($allFiles | Where-Object { $_.Name.ToLowerInvariant().EndsWith('.target') -or $_.Name.ToLowerInvariant().EndsWith('.target.gz') })
    $images = @($allFiles | Where-Object Extension -in @('.png','.jpg','.jpeg','.webp'))
    $rigs = @(Get-ChildItem -LiteralPath (Join-Path $destination 'rigs') -File -Recurse -ErrorAction SilentlyContinue)
    $poses = @(Get-ChildItem -LiteralPath (Join-Path $destination 'poses') -File -Recurse -ErrorAction SilentlyContinue)
    $nodeTrees = @(Get-ChildItem -LiteralPath (Join-Path $destination 'node_trees') -File -Recurse -ErrorAction SilentlyContinue)
    $baseMeshes = @(Get-ChildItem -LiteralPath (Join-Path $destination '3dobjs') -File -Recurse -Include '*.obj' -ErrorAction SilentlyContinue)
    $stagedBaseMesh = Join-Path $destination '3dobjs/base.obj'
    if (-not (Test-Path -LiteralPath $stagedBaseMesh) -or
        (Get-Item -LiteralPath $stagedBaseMesh).Length -lt 1024) {
        throw 'MPFB2 hm08 reference mesh was not staged at assets/makehuman/mpfb2/3dobjs/base.obj.'
    }

    $report = [ordered]@{
        provider = 'MakeHuman Community / MPFB2'
        source = $sourceUrl
        sourceRef = $SourceRef
        sourceCommit = (git -C $checkout rev-parse HEAD).Trim()
        licenseFile = 'assets/makehuman/licenses/MPFB2-LICENSE.ASSETS.md'
        includedDataRoot = 'assets/makehuman/mpfb2'
        totalFiles = $allFiles.Count
        targetFiles = $targets.Count
        illustrationFiles = $images.Count
        rigFiles = $rigs.Count
        poseFiles = $poses.Count
        nodeTreeFiles = $nodeTrees.Count
        baseMeshFiles = $baseMeshes.Count
        targetMetadata = 'targets/target.json'
        macroMetadata = 'targets/macrodetails/macro.json'
        stagedAtUtc = [DateTime]::UtcNow.ToString('o')
    }
    $reportPath = Join-Path $destination 'makeskin-import-manifest.json'
    $report | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 $reportPath
    Write-Host ("MPFB2 data staged: files={0}, targets={1}, images={2}, rigs={3}, poses={4}, node trees={5}, base meshes={6}" -f $allFiles.Count,$targets.Count,$images.Count,$rigs.Count,$poses.Count,$nodeTrees.Count,$baseMeshes.Count)
    Write-Host "Destination: $destination"
} finally {
    if (Test-Path $tempRoot) { Remove-Item $tempRoot -Recurse -Force -ErrorAction SilentlyContinue }
}
