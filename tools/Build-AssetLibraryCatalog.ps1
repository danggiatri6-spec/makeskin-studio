[CmdletBinding()]
param(
    [string]$AssetRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [string]$OutputPath = (Join-Path $PSScriptRoot "..\assets\makehuman\asset-library.json")
)
$ErrorActionPreference = "Stop"
$AssetRoot = [IO.Path]::GetFullPath($AssetRoot)
$OutputPath = [IO.Path]::GetFullPath($OutputPath)
if (-not (Test-Path -LiteralPath $AssetRoot)) { throw "Asset root not found: $AssetRoot" }

function Get-Field([string]$Path, [string]$Key) {
    if (-not (Test-Path -LiteralPath $Path)) { return "" }
    $pattern = "^\s*" + [regex]::Escape($Key) + "\s+(.+?)\s*$"
    $found = ""
    foreach ($line in (Get-Content -LiteralPath $Path -TotalCount 80)) {
        if ($line -match $pattern) { $found = $Matches[1].Trim().Trim('"') }
    }
    return $found
}

function Get-Category([string]$Relative, [string]$Extension) {
    $path = $Relative.ToLowerInvariant().Replace("\", "/")
    if ($path -match '(^|/)(shoes?|boots?|sandals?)(/|_|\.)' -or $path -match '(shoe|boot|sandal|footwear)') { return "鞋子" }
    if ($path -match '(hair|eyebrow|eyelash|beard|moustache)') { return "Hair" }
    if ($path -match '(skin|skins|eye_material|eyematerial|/eyes/|teeth|tongue|mpfb2/textures/|mpfb2/uv_layers/)') { return "Skin" }
    if ($path -match '(bodyparts0[1-6]|equipment0[1-3]|glasses0[1-2]|gloves01|hats0[1-4]|jewelry0[1-2]|masks0[1-2]|nails)') { return "配饰" }
    if ($path -match '(cloth|clothes|dress|shirt|pants|skirt|suit|underwear|sock|costume)') { return "Cloth" }
    if ($Extension -match '^\.target(\.gz)?$' -or $path -match '(target|morph|macrodetails|basemesh|proxy|topolog|pose|viseme|faceunit|3dobjs|rigs|expressions)') { return "Shape" }
    return "配饰"
}

function Get-Relative([string]$Path) {
    $root = $AssetRoot.TrimEnd([IO.Path]::DirectorySeparatorChar)
    return $Path.Substring($root.Length).TrimStart([IO.Path]::DirectorySeparatorChar).Replace("\", "/")
}

function Get-Preview([IO.FileInfo]$File) {
    $baseName = $File.BaseName
    if ($File.Name.ToLowerInvariant().EndsWith(".target.gz")) {
        $baseName = $File.Name.Substring(0, $File.Name.Length - ".target.gz".Length)
    }
    $base = [IO.Path]::Combine($File.DirectoryName, $baseName)
    foreach ($extension in @(".thumb", ".png", ".jpg", ".jpeg", ".webp")) {
        $candidate = $base + $extension
        if (Test-Path -LiteralPath $candidate) { return (Get-Relative $candidate) }
    }
    if ($File.Extension.ToLowerInvariant() -notin @(".mhclo", ".proxy", ".mhmat")) { return "" }
    $reference = Get-Field $File.FullName "thumbnail"
    if (-not $reference) { $reference = Get-Field $File.FullName "thumbnail_file" }
    if ($reference) {
        $candidate = [IO.Path]::GetFullPath([IO.Path]::Combine($File.DirectoryName, $reference))
        $rootPrefix = $AssetRoot.TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
        if ($candidate.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $candidate)) {
            return (Get-Relative $candidate)
        }
    }
    return ""
}

$allowedExtensions = @(".mhclo", ".proxy", ".mhmat", ".target", ".obj", ".mhpose", ".bvh", ".png", ".jpg", ".jpeg", ".webp", ".bmp", ".tif", ".tiff")
$files = @(Get-ChildItem -LiteralPath $AssetRoot -File -Recurse | Where-Object {
    $extension = $_.Extension.ToLowerInvariant()
    $allowedExtensions -contains $extension -or $_.Name.ToLowerInvariant().EndsWith(".target.gz")
})

$packManifest = $null
$packManifestPath = Join-Path $AssetRoot "asset-packs-manifest.json"
if (Test-Path -LiteralPath $packManifestPath) {
    $packManifest = Get-Content -LiteralPath $packManifestPath -Raw | ConvertFrom-Json
}
$mh2Manifest = $null
$mh2ManifestPath = Join-Path $AssetRoot "mh2-community-download-manifest.json"
if (Test-Path -LiteralPath $mh2ManifestPath) {
    $mh2Manifest = Get-Content -LiteralPath $mh2ManifestPath -Raw | ConvertFrom-Json
}
$legacyManifest = $null
$legacyManifestPath = Join-Path $AssetRoot "download-manifest.json"
if (Test-Path -LiteralPath $legacyManifestPath) {
    $legacyManifest = Get-Content -LiteralPath $legacyManifestPath -Raw | ConvertFrom-Json
}

$assetMetadataByKey = @{}
$assetMetadataPath = Join-Path $AssetRoot "asset-pack-metadata.json"
if (Test-Path -LiteralPath $assetMetadataPath) {
    $assetMetadataRows = Get-Content -LiteralPath $assetMetadataPath -Raw | ConvertFrom-Json
    foreach ($row in @($assetMetadataRows)) {
        $key = ("$($row.packId)|$($row.name)").ToLowerInvariant()
        $assetMetadataByKey[$key] = $row
    }
}

$entries = @()
foreach ($file in $files) {
    $relative = Get-Relative $file.FullName
    $extension = $file.Extension.ToLowerInvariant()
    if ($file.Name.ToLowerInvariant().EndsWith(".target.gz")) { $extension = ".target.gz" }

    $packId = ""
    if ($relative -match '^community-packs/([^/]+)/') {
        $packId = $Matches[1]
    } elseif ($relative -match '^mh2-community-packs/([^/]+)/') {
        $packId = $Matches[1]
    } elseif ($relative -match '^packs/([^/]+)/') {
        $packId = $Matches[1]
    } elseif ($relative -match '^mpfb2/') {
        $packId = "mpfb2"
    }

    $license = "unknown"
    $source = "Unverified local asset"
    $sourcePage = ""
    $author = ""
    $attributionStatus = "not-required"
    $category = Get-Category $relative $extension

    if ($relative -match '^community-packs/([^/]+)/') {
        if ($packManifest) {
            $packRecord = $packManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($packRecord) {
                $license = $packRecord.license
                $source = "MakeHuman Community"
                $sourcePage = $packRecord.page
                if ($packRecord.id -eq "makehuman_system_assets" -and $relative -match '^community-packs/[^/]+/(.+)$') {
                    $category = Get-Category $Matches[1] $extension
                } else {
                    $category = $packRecord.category
                }
                if ($license -match '^CC-BY') { $attributionStatus = "author-review-required" }
            }
        }
    } elseif ($relative -match '^mh2-community-packs/([^/]+)/') {
        if ($mh2Manifest) {
            $mh2Pack = $mh2Manifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($mh2Pack) {
                $license = $mh2Pack.license
                $source = "MakeHuman 2 curated PBR community repository"
                $sourcePage = "https://github.com/" + $mh2Pack.repository
                $author = $mh2Pack.author
                $attributionStatus = $mh2Pack.attributionStatus
                if ($mh2Pack.category -eq "Mixed" -and $relative -match '^mh2-community-packs/[^/]+/(.+)$') {
                    $category = Get-Category $Matches[1] $extension
                } else {
                    $category = $mh2Pack.category
                }
            }
        }
    } elseif ($relative -match '^packs/([^/]+)/') {
        if ($legacyManifest) {
            $legacyPack = $legacyManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($legacyPack) {
                $license = $legacyPack.license
                $source = "MakeHuman Community"
                $sourcePage = $legacyPack.url
            }
        }
    } elseif ($relative -match '^mpfb2/') {
        $license = "CC0-1.0"
        $source = "MPFB2"
        $sourcePage = "https://github.com/makehumancommunity/mpfb2"
    } elseif ($relative -match '^morphs/') {
        $license = "CC0-1.0"
        $source = "MakeHuman Community"
        $sourcePage = "https://github.com/makehumancommunity/makehuman"
    }

    $pageAsset = $null
    $assetLicense = ""
    if ($extension -in @(".mhclo", ".proxy", ".mhmat", ".target")) {
        $assetAuthor = Get-Field $file.FullName "author"
        if (-not $assetAuthor) { $assetAuthor = Get-Field $file.FullName "authors" }
        if ($assetAuthor) {
            $author = $assetAuthor
            $attributionStatus = "asset-author-embedded"
        }
        $assetLicense = Get-Field $file.FullName "license"
    }

    $assetBase = $file.Name
    if ($assetBase.ToLowerInvariant().EndsWith(".target.gz")) {
        $assetBase = $assetBase.Substring(0, $assetBase.Length - ".target.gz".Length)
    } else {
        $assetBase = [IO.Path]::GetFileNameWithoutExtension($assetBase)
    }
    $metadataKey = ("$packId|$assetBase").ToLowerInvariant()
    if ($assetMetadataByKey.ContainsKey($metadataKey)) {
        $pageAsset = $assetMetadataByKey[$metadataKey]
        if (-not $author) { $author = $pageAsset.author }
        if ($pageAsset.license) { $license = $pageAsset.license }
        if ($pageAsset.author) { $attributionStatus = "asset-author-from-source-page" }
    }

    if ($assetLicense) { $license = $assetLicense }
    if ($license -match '^CC-BY' -and -not $author) { $attributionStatus = "author-review-required" }

    $imageExtensions = @(".png", ".jpg", ".jpeg", ".webp", ".bmp", ".tif", ".tiff")
    $isImageAsset = $imageExtensions -contains $extension
    $previewPath = if ($isImageAsset) { $relative } else { Get-Preview $file }
    $displayName = $file.Name
    if ($displayName.ToLowerInvariant().EndsWith(".target.gz")) {
        $displayName = $displayName.Substring(0, $displayName.Length - ".target.gz".Length)
    } else {
        $displayName = $file.BaseName
    }

    $entries += [pscustomobject]@{
        id = ($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]', '-')
        name = $displayName
        category = $category
        relativePath = $relative
        format = $extension.TrimStart('.')
        packId = $packId
        source = $source
        sourcePage = $sourcePage
        author = $author
        license = $license
        attributionStatus = $attributionStatus
        assetSourceUrl = if ($pageAsset) { $pageAsset.sourceUrl } else { "" }
        thumbnailSourceUrl = if ($pageAsset) { $pageAsset.thumbnailUrl } else { "" }
        sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes = $file.Length
        thumbnailPath = $previewPath
        previewStatus = if ($isImageAsset) { "source-image" } elseif ($previewPath) { "source-thumbnail" } else { "model-render-pending" }
        compatibility = "unverified"
    }
}

$document = [ordered]@{
    schemaVersion = 1
    generatedUtc = [DateTime]::UtcNow.ToString("o")
    assetRoot = "assets/makehuman"
    categories = @("Shape", "Skin", "Cloth", "Hair", "鞋子", "配饰")
    totalAssets = $entries.Count
    entries = $entries
}
$document | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host ("Indexed {0} assets into {1}" -f $entries.Count, $OutputPath)
Write-Host "Catalog includes source, license, author/attribution status, SHA-256, thumbnail and compatibility metadata."
