[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [switch]$SkipFemaleSkins,
    [switch]$SkipMaleSkins,
    [switch]$SkipSystemAssets
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$InstallRoot = [System.IO.Path]::GetFullPath($InstallRoot)
$DownloadRoot = Join-Path $env:TEMP "MakeSkinStudio-MakeHuman-Downloads"
$PacksRoot = Join-Path $InstallRoot "packs"
New-Item -ItemType Directory -Force -Path $InstallRoot, $DownloadRoot, $PacksRoot | Out-Null

$packs = @()
if (-not $SkipSystemAssets) {
    $packs += [pscustomobject]@{ Id="makehuman-system-assets"; Name="MakeHuman System Assets"; File="makehuman_system_assets.zip"; Url="https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip"; License="CC0-1.0" }
}
if (-not $SkipFemaleSkins) {
    $packs += [pscustomobject]@{ Id="makehuman-skins-female"; Name="Natural Female Skins"; File="skins01.zip"; Url="https://files.makehumancommunity.org/asset_packs/skins01/skins01_cc0.zip"; License="CC0-1.0" }
}
if (-not $SkipMaleSkins) {
    $packs += [pscustomobject]@{ Id="makehuman-skins-male"; Name="Natural Male Skins"; File="skins02.zip"; Url="https://files.makehumancommunity.org/asset_packs/skins02/skins02_cc0.zip"; License="CC0-1.0" }
}

$packResults = @()
foreach ($pack in $packs) {
    $zip = Join-Path $DownloadRoot $pack.File
    $destination = Join-Path $PacksRoot $pack.Id
    if (-not (Test-Path $zip)) {
        Write-Host "Downloading $($pack.Name)..."
        Invoke-WebRequest -Uri $pack.Url -OutFile $zip
    } else {
        Write-Host "Using cached archive: $zip"
    }
    $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
    if (-not (Test-Path $destination)) {
        New-Item -ItemType Directory -Force -Path $destination | Out-Null
        Write-Host "Extracting $($pack.Name) with its original directory structure..."
        Expand-Archive -LiteralPath $zip -DestinationPath $destination -Force
    } else {
        Write-Host "Keeping existing extracted pack: $destination"
    }

    $files = @(Get-ChildItem -LiteralPath $destination -File -Recurse)
    $proxyFiles = @($files | Where-Object { $_.Extension -in @(".proxy", ".mhclo") })
    $materialFiles = @($files | Where-Object { $_.Extension -eq ".mhmat" })
    $imageFiles = @($files | Where-Object { $_.Extension -in @(".png", ".jpg", ".jpeg", ".tif", ".tiff") })
    $packResults += [pscustomobject]@{
        id=$pack.Id; name=$pack.Name; url=$pack.Url; license=$pack.License
        archive=$pack.File; archiveSha256=$hash; extractedDirectory=("packs/" + $pack.Id)
        fileCount=$files.Count; proxyCount=$proxyFiles.Count
        materialCount=$materialFiles.Count; imageCount=$imageFiles.Count
    }
    Write-Host ("  files={0}, proxies={1}, materials={2}, images={3}" -f $files.Count, $proxyFiles.Count, $materialFiles.Count, $imageFiles.Count)
}

$makeHumanRevision = "a8bc2d54ff0ac92e78ff71431b1023eda42bf482"
$licensePath = Join-Path $InstallRoot "CC0-LICENSE.txt"
$licenseUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/$makeHumanRevision/LICENSE.ASSETS.md"
Invoke-WebRequest -Uri $licenseUrl -OutFile $licensePath
# Download the official MakeHuman face/head TARGET assets. The upstream repository
# explicitly separates AGPL program code from CC0 graphical assets; TARGET files
# are graphical assets and are covered by LICENSE.ASSETS.md.
$faceTargetCategories = @("cheek", "chin", "ears", "eyebrows", "eyes", "forehead", "head", "mouth", "nose", "asym")
$faceTargetsRoot = Join-Path $InstallRoot "targets"
$existingFaceManifest = Join-Path $InstallRoot "face-target-manifest.json"
if (Test-Path -LiteralPath $existingFaceManifest) {
    try {
        $previousRevision = (Get-Content -LiteralPath $existingFaceManifest -Raw | ConvertFrom-Json).sourceRevision
        if ($previousRevision -ne $makeHumanRevision -and (Test-Path -LiteralPath $faceTargetsRoot)) {
            Remove-Item -LiteralPath $faceTargetsRoot -Recurse -Force
        }
    } catch {
        if (Test-Path -LiteralPath $faceTargetsRoot) {
            Remove-Item -LiteralPath $faceTargetsRoot -Recurse -Force
        }
    }
}
New-Item -ItemType Directory -Force -Path $faceTargetsRoot | Out-Null
$treeUrl = "https://api.github.com/repos/makehumancommunity/makehuman/git/trees/$($makeHumanRevision)?recursive=1"
Write-Host "Discovering official MakeHuman face morph targets at $makeHumanRevision..."
$apiHeaders = @{
    "User-Agent" = "MakeSkinStudio-Asset-Installer"
    "Accept" = "application/vnd.github+json"
}
if (-not [string]::IsNullOrWhiteSpace($env:GITHUB_TOKEN)) {
    $apiHeaders["Authorization"] = "Bearer $($env:GITHUB_TOKEN)"
}
$upstreamTree = Invoke-RestMethod -Uri $treeUrl -Headers $apiHeaders
$categoryPattern = ($faceTargetCategories | ForEach-Object { [regex]::Escape($_) }) -join "|"
$targetPrefix = "makehuman/data/targets/"
$faceTargetFiles = @($upstreamTree.tree | Where-Object {
    $_.type -eq "blob" -and
    $_.path -match ("^" + [regex]::Escape($targetPrefix) + "(" + $categoryPattern + ")/.+\.target$")
} | Sort-Object path)
if ($faceTargetFiles.Count -lt 1) {
    throw "No official face TARGET assets were discovered at pinned MakeHuman revision $makeHumanRevision."
}
$downloadedFaceTargets = 0
foreach ($target in $faceTargetFiles) {
    $relative = $target.path.Substring($targetPrefix.Length)
    $destination = Join-Path $faceTargetsRoot ($relative.Replace("/", [IO.Path]::DirectorySeparatorChar))
    $destinationDirectory = Split-Path -Parent $destination
    New-Item -ItemType Directory -Force -Path $destinationDirectory | Out-Null
    if (Test-Path -LiteralPath $destination) {
        if ((Get-Item -LiteralPath $destination).Length -eq [int64]$target.size) {
            continue
        }
        Remove-Item -LiteralPath $destination -Force
    }
    $rawUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/$makeHumanRevision/$($target.path)"
    Invoke-WebRequest -Uri $rawUrl -OutFile $destination
    if (!(Test-Path -LiteralPath $destination) -or
        (Get-Item -LiteralPath $destination).Length -ne [int64]$target.size) {
        throw "Downloaded TARGET file size does not match the pinned Git tree: $($target.path)"
    }
    $downloadedFaceTargets++
}
$installedFaceTargets = @(Get-ChildItem -LiteralPath $faceTargetsRoot -File -Filter "*.target" -Recurse)
if ($installedFaceTargets.Count -lt $faceTargetFiles.Count) {
    throw "Face TARGET installation incomplete: expected at least $($faceTargetFiles.Count), found $($installedFaceTargets.Count)."
}
$faceTargetManifest = [pscustomobject]@{
    manifestVersion = 1
    provider = "MakeHuman Community"
    sourceRepository = "https://github.com/makehumancommunity/makehuman"
    sourceRevision = $makeHumanRevision
    sourcePath = "makehuman/data/targets"
    installedPath = "targets"
    license = "CC0-1.0"
    licenseSource = "LICENSE.ASSETS.md"
    categoryCounts = @{}
    targetCount = $installedFaceTargets.Count
}
foreach ($category in $faceTargetCategories) {
    $faceTargetManifest.categoryCounts[$category] = @(
        Get-ChildItem -LiteralPath (Join-Path $faceTargetsRoot $category) -File -Filter "*.target" -Recurse -ErrorAction SilentlyContinue
    ).Count
}
$faceTargetManifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $InstallRoot "face-target-manifest.json") -Encoding UTF8

# Download the deterministic body-shape TARGET subset used by Offline Avatar Auto-Fit.
# Keep the original category directory structure so TARGET references remain traceable.
$bodyTargetCategories = @("armslegs", "bodyshapes", "buttocks", "stomach", "torso", "breast")
$bodyTargetFiles = @($upstreamTree.tree | Where-Object {
    if ($_.type -ne "blob" -or $_.path -notmatch ("^" + [regex]::Escape($targetPrefix) + "([^/]+)/.+\.target$")) {
        return $false
    }
    $category = $Matches[1]
    if ($category -notin $bodyTargetCategories) { return $false }
    # The breast directory contains a large combinatorial age/weight/cup/firmness
    # matrix. Keep the generic sculpting controls, not every demographic preset.
    if ($category -eq "breast" -and $_.path -match "/female-") { return $false }
    return $true
} | Sort-Object path)
$bodyTargetsRoot = Join-Path $InstallRoot "targets"
$downloadedBodyTargets = 0
foreach ($target in $bodyTargetFiles) {
    $relative = $target.path.Substring($targetPrefix.Length)
    $destination = Join-Path $bodyTargetsRoot ($relative.Replace("/", [IO.Path]::DirectorySeparatorChar))
    $destinationDirectory = Split-Path -Parent $destination
    New-Item -ItemType Directory -Force -Path $destinationDirectory | Out-Null
    if (Test-Path -LiteralPath $destination) {
        if ((Get-Item -LiteralPath $destination).Length -eq [int64]$target.size) {
            continue
        }
        Remove-Item -LiteralPath $destination -Force
    }
    $rawUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/$makeHumanRevision/$($target.path)"
    Invoke-WebRequest -Uri $rawUrl -OutFile $destination
    if (!(Test-Path -LiteralPath $destination) -or
        (Get-Item -LiteralPath $destination).Length -ne [int64]$target.size) {
        throw "Downloaded body TARGET file size does not match the pinned Git tree: $($target.path)"
    }
    $downloadedBodyTargets++
}
$installedBodyTargets = @($bodyTargetFiles | ForEach-Object {
    $relative = $_.path.Substring($targetPrefix.Length)
    Join-Path $bodyTargetsRoot ($relative.Replace("/", [IO.Path]::DirectorySeparatorChar))
} | Where-Object { Test-Path -LiteralPath $_ })
if ($installedBodyTargets.Count -ne $bodyTargetFiles.Count) {
    throw "Body TARGET installation incomplete: expected $($bodyTargetFiles.Count), found $($installedBodyTargets.Count)."
}
$bodyTargetManifest = [pscustomobject]@{
    manifestVersion = 1
    provider = "MakeHuman Community"
    sourceRepository = "https://github.com/makehumancommunity/makehuman"
    sourceRevision = $makeHumanRevision
    sourcePath = "makehuman/data/targets"
    installedPath = "targets"
    license = "CC0-1.0"
    licenseSource = "LICENSE.ASSETS.md"
    categoryCounts = @{}
    targetCount = $installedBodyTargets.Count
}
foreach ($category in $bodyTargetCategories) {
    $bodyTargetManifest.categoryCounts[$category] = @($bodyTargetFiles | Where-Object {
        $_.path -match ("^" + [regex]::Escape($targetPrefix + $category + "/"))
    }).Count
}
$bodyTargetManifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $InstallRoot "body-target-manifest.json") -Encoding UTF8

# Validate every morph file referenced by the checked-in body mapping catalog.
$bodyMorphMapPath = Join-Path $PSScriptRoot "..\assets\makehuman\body-morph-mappings.json"
if (-not (Test-Path -LiteralPath $bodyMorphMapPath)) {
    $bodyMorphMapPath = Join-Path $InstallRoot "body-morph-mappings.json"
}
if (-not (Test-Path -LiteralPath $bodyMorphMapPath)) {
    throw "Body morph mapping catalog was not found: $bodyMorphMapPath"
}
$bodyMorphMap = Get-Content -LiteralPath $bodyMorphMapPath -Raw | ConvertFrom-Json
$bodyMappingReferences = @($bodyMorphMap.mappings | ForEach-Object { $_.targets } | ForEach-Object {
    @($_.decrease, $_.increase) | Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
})
$missingBodyMappings = @($bodyMappingReferences | Where-Object {
    -not (Test-Path -LiteralPath (Join-Path $bodyTargetsRoot $_))
})
if ($missingBodyMappings.Count -gt 0) {
    throw ("Body morph mapping references missing TARGET files: " + ($missingBodyMappings -join ", "))
}
Write-Host ("Validated body morph mapping references: {0}." -f $bodyMappingReferences.Count)

Write-Host ("Installed official CC0 body TARGET assets: {0} total ({1} downloaded this run)." -f $installedBodyTargets.Count, $downloadedBodyTargets)

Write-Host ("Installed official CC0 face TARGET assets: {0} total ({1} downloaded this run)." -f $installedFaceTargets.Count, $downloadedFaceTargets)

$manifest = [pscustomobject]@{
    manifestVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman Community"; assetLicense="CC0-1.0"
    licenseFile="CC0-LICENSE.txt"; packs=$packResults
    faceTargets=[pscustomobject]@{
        sourceRepository="https://github.com/makehumancommunity/makehuman"
        sourceRevision=$makeHumanRevision
        license="CC0-1.0"
        manifestFile="face-target-manifest.json"
        targetCount=$installedFaceTargets.Count
    }
    bodyTargets=[pscustomobject]@{
        sourceRepository="https://github.com/makehumancommunity/makehuman"
        sourceRevision=$makeHumanRevision
        license="CC0-1.0"
        manifestFile="body-target-manifest.json"
        targetCount=$installedBodyTargets.Count
    }
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "download-manifest.json") -Encoding UTF8

# Build a discoverable catalog without flattening or modifying the source assets.
function Get-MhMatValue([string]$Path, [string]$Key) {
    $line = Get-Content -LiteralPath $Path | Where-Object {
        $_ -match ("^\s*" + [regex]::Escape($Key) + "\s+(.+?)\s*$")
    } | Select-Object -Last 1
    if ($null -eq $line) { return "" }
    if ($line -match ("^\s*" + [regex]::Escape($Key) + "\s+(.+?)\s*$")) {
        return $Matches[1].Trim()
    }
    return ""
}
function Get-AssetRelativePath([string]$Path) {
    $separators = [char[]]@([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar)
    $root = $InstallRoot.TrimEnd($separators)
    $relative = $Path.Substring($root.Length).TrimStart($separators)
    return $relative.Replace([string][IO.Path]::DirectorySeparatorChar, "/").Replace([string][IO.Path]::AltDirectorySeparatorChar, "/")
}

$skinEntries = @()
$proxyEntries = @()
foreach ($packRoot in (Get-ChildItem -LiteralPath $PacksRoot -Directory -ErrorAction SilentlyContinue)) {
    $mhmatFiles = @(Get-ChildItem -LiteralPath $packRoot.FullName -File -Filter "*.mhmat" -Recurse)
    foreach ($materialFile in $mhmatFiles) {
        $diffuse = Get-MhMatValue -Path $materialFile.FullName -Key "diffuseTexture"
        if ([string]::IsNullOrWhiteSpace($diffuse)) { continue }
        $texturePath = Join-Path $materialFile.DirectoryName ($diffuse.Replace("/", [string][IO.Path]::DirectorySeparatorChar))
        $skinEntries += [pscustomobject]@{
            id = (Get-AssetRelativePath $materialFile.FullName)
            name = [IO.Path]::GetFileNameWithoutExtension($materialFile.Name)
            packId = $packRoot.Name
            materialPath = (Get-AssetRelativePath $materialFile.FullName)
            diffuseTexture = $diffuse
            texturePath = if (Test-Path -LiteralPath $texturePath) { Get-AssetRelativePath $texturePath } else { "" }
            textureExists = (Test-Path -LiteralPath $texturePath)
            license = "CC0-1.0"
            uvCompatibility = "unverified"
        }
    }

    $proxyFiles = @(Get-ChildItem -LiteralPath $packRoot.FullName -File -Filter "*.proxy" -Recurse)
    foreach ($proxyFile in $proxyFiles) {
        $obj = Get-MhMatValue -Path $proxyFile.FullName -Key "obj_file"
        $material = Get-MhMatValue -Path $proxyFile.FullName -Key "material"
        $baseMesh = Get-MhMatValue -Path $proxyFile.FullName -Key "basemesh"
        $objPath = if ($obj) { Join-Path $proxyFile.DirectoryName $obj } else { "" }
        if ($objPath -and -not (Test-Path -LiteralPath $objPath) -and [IO.Path]::GetExtension($objPath) -eq "") {
            $objPath += ".obj"
        }
        $materialPath = if ($material) { Join-Path $proxyFile.DirectoryName $material } else { "" }
        $proxyEntries += [pscustomobject]@{
            id = (Get-AssetRelativePath $proxyFile.FullName)
            name = [IO.Path]::GetFileNameWithoutExtension($proxyFile.Name)
            packId = $packRoot.Name
            proxyPath = (Get-AssetRelativePath $proxyFile.FullName)
            objFile = $obj
            objPath = if ($objPath -and (Test-Path -LiteralPath $objPath)) { Get-AssetRelativePath $objPath } else { "" }
            materialFile = $material
            materialPath = if ($materialPath -and (Test-Path -LiteralPath $materialPath)) { Get-AssetRelativePath $materialPath } else { "" }
            basemesh = $baseMesh
            license = "CC0-1.0"
            compatibility = "unverified"
        }
    }
}
[pscustomobject]@{ catalogVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o"); assetLicense="CC0-1.0"; entries=$skinEntries } |
    ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "skin-catalog.json") -Encoding UTF8
[pscustomobject]@{ catalogVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o"); assetLicense="CC0-1.0"; entries=$proxyEntries } |
    ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "proxy-catalog.json") -Encoding UTF8
Write-Host ("Catalogs generated: {0} skin materials, {1} proxy definitions." -f $skinEntries.Count, $proxyEntries.Count)
Write-Host ""
Write-Host "MakeHuman CC0 assets installed to: $InstallRoot"
Write-Host "Archive hashes and extracted file counts recorded in download-manifest.json."
Write-Host "Original archive paths are preserved so relative OBJ/MHMAT/texture references remain valid."
Write-Host "This script installs assets only; it does not install MakeHuman or Blender."
