[CmdletBinding()]
param(
    [string]$AssetRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [string]$OutputPath = (Join-Path $PSScriptRoot "..\assets\makehuman\asset-library.json")
)
$ErrorActionPreference = "Stop"
$AssetRoot = [IO.Path]::GetFullPath($AssetRoot)
$OutputPath = [IO.Path]::GetFullPath($OutputPath)
if (-not (Test-Path -LiteralPath $AssetRoot)) { throw "Asset root not found: $AssetRoot" }

function Get-Field([string]$Path,[string]$Key) {
    if (-not (Test-Path -LiteralPath $Path)) { return "" }
    $m = Select-String -LiteralPath $Path -Pattern ("^\s*" + [regex]::Escape($Key) + "\s+(.+?)\s*$") | Select-Object -Last 1
    if ($m) { return $m.Matches[0].Groups[1].Value.Trim().Trim('"') }
    return ""
}
function Get-Category([string]$Relative,[string]$Extension) {
    $p=$Relative.ToLowerInvariant().Replace("\","/")
    if ($p -match '(^|/)(shoes?|boots?|sandals?)(/|_|\.)' -or $p -match '(shoe|boot|sandal)') { return "鞋子" }
    if ($p -match '(hair|eyebrow|eyelash|beard|moustache)') { return "Hair" }
    if ($p -match '(skin|skins|eye_material|eyematerial|teeth|tongue)') { return "Skin" }
    if ($p -match 'community-packs/(bodyparts0[1-6]|equipment0[1-3]|glasses0[1-2]|gloves01|hats0[1-4]|jewelry0[1-2]|masks0[1-2])/') { return "配饰" }
    if ($p -match '(cloth|clothes|dress|shirt|pants|skirt|suit|underwear|sock)') { return "Cloth" }
    if ($Extension -match '^\.target(\.gz)?$' -or $p -match '(target|morph|macrodetails|basemesh|proxy|topolog|pose|viseme|faceunit|3dobjs)') { return "Shape" }
    return "配饰"
}
function Get-Relative([string]$Path) {
    return $Path.Substring($AssetRoot.TrimEnd([IO.Path]::DirectorySeparatorChar).Length).TrimStart([IO.Path]::DirectorySeparatorChar).Replace("\\","/")
}
function Get-Preview([IO.FileInfo]$File) {
    $baseName=$File.BaseName
    if ($File.Name.ToLowerInvariant().EndsWith(".target.gz")) {
        $baseName=$File.Name.Substring(0,$File.Name.Length - ".target.gz".Length)
    }
    $base=[IO.Path]::Combine($File.DirectoryName,$baseName)
    foreach ($ext in @(".thumb",".png",".jpg",".jpeg",".webp")) {
        $candidate=$base+$ext
        if (Test-Path -LiteralPath $candidate) { return (Get-Relative $candidate) }
    }
    $ref=Get-Field $File.FullName "thumbnail"
    if (-not $ref) { $ref=Get-Field $File.FullName "thumbnail_file" }
    if ($ref) {
        $candidate=[IO.Path]::GetFullPath([IO.Path]::Combine($File.DirectoryName,$ref))
        if ($candidate.StartsWith($AssetRoot,[StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $candidate)) { return (Get-Relative $candidate) }
    }
    return ""
}
$allowed=@(".mhclo",".proxy",".mhmat",".target",".obj",".mhpose",".bvh",".target.gz")
$files=Get-ChildItem -LiteralPath $AssetRoot -File -Recurse | Where-Object {
    $ext=$_.Extension.ToLowerInvariant()
    $allowed -contains $ext -or $_.Name.ToLowerInvariant().EndsWith(".target.gz")
}
# Load pack and per-asset attribution manifests once.
$packManifestPath=Join-Path $AssetRoot "asset-packs-manifest.json"
$packManifest=$null
if (Test-Path -LiteralPath $packManifestPath) {
    $packManifest=Get-Content -LiteralPath $packManifestPath -Raw | ConvertFrom-Json
}
$mh2Manifest=$null
$mh2ManifestPath=Join-Path $AssetRoot "mh2-community-download-manifest.json"
if (Test-Path -LiteralPath $mh2ManifestPath) {
    $mh2Manifest=Get-Content -LiteralPath $mh2ManifestPath -Raw | ConvertFrom-Json
}
$legacyManifest=$null
$legacyManifestPath=Join-Path $AssetRoot "download-manifest.json"
if (Test-Path -LiteralPath $legacyManifestPath) {
    $legacyManifest=Get-Content -LiteralPath $legacyManifestPath -Raw | ConvertFrom-Json
}
$assetMetadataByKey=@{}
$assetMetadataPath=Join-Path $AssetRoot "asset-pack-metadata.json"
if (Test-Path -LiteralPath $assetMetadataPath) {
    $assetMetadataRows=Get-Content -LiteralPath $assetMetadataPath -Raw | ConvertFrom-Json
    foreach ($row in @($assetMetadataRows)) {
        $assetMetadataByKey[("$($row.packId)|$($row.name)").ToLowerInvariant()]=$row
    }
}
$entries=@()
foreach ($file in $files) {
    $relative=Get-Relative $file.FullName
    $ext=$file.Extension.ToLowerInvariant()
    if ($file.Name.ToLowerInvariant().EndsWith(".target.gz")) { $ext=".target.gz" }
    $metadataPath=$file.FullName
    $packId=""
    if ($relative -match '^community-packs/([^/]+)/') { $packId=$Matches[1] }
    elseif ($relative -match '^packs/([^/]+)/') { $packId=$Matches[1] }
    elseif ($relative -match '^mh2-community-packs/([^/]+)/') { $packId=$Matches[1] }
    elseif ($relative -match '^mpfb2/') { $packId="mpfb2-shape-targets" }
    $license="unknown"
    $source="Unverified local asset"
    $sourcePage=""
    $category=Get-Category $relative $ext
    $author=""
    $attributionStatus="not-required"
    if ($relative -match '^community-packs/([^/]+)/') {
        if ($packManifest) {
            $packRecord=$packManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($packRecord) {
                $license=$packRecord.license
                $source="MakeHuman Community"
                $sourcePage=$packRecord.page
                # The official pack manifest is authoritative. Filename-only
                # heuristics misclassify target packs such as animal01 as Accessories.
                if ($packRecord.id -eq "makehuman_system_assets" -and $relative -match '^community-packs/[^/]+/(.+) { $attributionStatus="author-review-required" }
            }
        }
    } elseif ($relative -match '^mh2-community-packs/([^/]+)/') {
        if ($mh2Manifest) {
            $mh2Pack=$mh2Manifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($mh2Pack) {
                $license=$mh2Pack.license
                $source="MakeHuman 2 curated PBR community repository"
                $sourcePage=("https://github.com/" + $mh2Pack.repository)
                $author=$mh2Pack.author
                $attributionStatus=$mh2Pack.attributionStatus
                if ($mh2Pack.category -eq "Mixed" -and $relative -match '^mh2-community-packs/[^/]+/(.+)$') {
                    $category=Get-Category $Matches[1] $ext
                } else {
                    $category=$mh2Pack.category
                }
            }
        }
    } elseif ($relative -match '^packs/([^/]+)/') {
        if ($legacyManifest) {
            $legacyPack=$legacyManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($legacyPack) {
                $license=$legacyPack.license; $source="MakeHuman Community"; $sourcePage=$legacyPack.url
            }
        }
    } elseif ($relative -match '^mpfb2/') {
        $license="CC0-1.0"; $source="MPFB2"; $sourcePage="https://github.com/makehumancommunity/mpfb2"
    } elseif ($relative -match '^morphs/') {
        $license="CC0-1.0"; $source="MakeHuman Community"; $sourcePage="https://github.com/makehumancommunity/makehuman"
    }
    $assetLicense=""
    if ($ext -in @(".mhclo",".proxy",".mhmat",".target")) {
        $assetAuthor=Get-Field $metadataPath "author"
        if (-not $assetAuthor) { $assetAuthor=Get-Field $metadataPath "authors" }
        if ($assetAuthor) {
            $author=$assetAuthor
            $attributionStatus="asset-author-embedded"
        }
        $assetLicense=Get-Field $metadataPath "license"
    }
    $assetBase=$file.Name
    if ($assetBase.ToLowerInvariant().EndsWith(".target.gz")) {
        $assetBase=$assetBase.Substring(0,$assetBase.Length - ".target.gz".Length)
    } else {
        $assetBase=[IO.Path]::GetFileNameWithoutExtension($assetBase)
    }
    $pageAsset=$assetMetadataByKey[("$packId|$assetBase").ToLowerInvariant()]
    if ($pageAsset) {
        if (-not $author) { $author=$pageAsset.author }
        if ($pageAsset.license) { $license=$pageAsset.license }
        if ($pageAsset.author) { $attributionStatus="asset-author-from-source-page" }
    }
    if ($assetLicense) { $license=$assetLicense }
    if ($license -match '^CC-BY' -and -not $author) { $attributionStatus="author-review-required" }
    $previewPath=Get-Preview $file
    $entries += [pscustomobject]@{
        id=($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]','-')
        name=$file.BaseName
        category=$category
        relativePath=$relative
        format=$ext.TrimStart('.')
        packId=$packId
        source=$source
        sourcePage=$sourcePage
        author=$author
        license=$license
        attributionStatus=$attributionStatus
        assetSourceUrl=if ($pageAsset) { $pageAsset.sourceUrl } else { "" }
        thumbnailSourceUrl=if ($pageAsset) { $pageAsset.thumbnailUrl } else { "" }
        sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes=$file.Length
        thumbnailPath=$previewPath
        previewStatus=if ($previewPath) { "source-thumbnail" } else { "model-render-pending" }
        compatibility="unverified"
    }
}
$document=[ordered]@{
    schemaVersion=1
    generatedUtc=[DateTime]::UtcNow.ToString("o")
    assetRoot="assets/makehuman"
    categories=@("Shape","Skin","Cloth","Hair","鞋子","配饰")
    totalAssets=$entries.Count
    entries=$entries
}
$document | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host ("Indexed {0} assets into {1}" -f $entries.Count,$OutputPath)
Write-Host "Every entry records its source, license, SHA-256, file path, thumbnail status and unverified compatibility state."
) {
                    $category=Get-Category $Matches[1] $ext
                } else {
                    $category=$mh2Pack.category
                }
            }
        }
    } elseif ($relative -match '^packs/([^/]+)/') {
        if ($legacyManifest) {
            $legacyPack=$legacyManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($legacyPack) {
                $license=$legacyPack.license; $source="MakeHuman Community"; $sourcePage=$legacyPack.url
            }
        }
    } elseif ($relative -match '^mpfb2/') {
        $license="CC0-1.0"; $source="MPFB2"; $sourcePage="https://github.com/makehumancommunity/mpfb2"
    } elseif ($relative -match '^morphs/') {
        $license="CC0-1.0"; $source="MakeHuman Community"; $sourcePage="https://github.com/makehumancommunity/makehuman"
    }
    $assetLicense=""
    if ($ext -in @(".mhclo",".proxy",".mhmat",".target")) {
        $assetAuthor=Get-Field $metadataPath "author"
        if (-not $assetAuthor) { $assetAuthor=Get-Field $metadataPath "authors" }
        if ($assetAuthor) { $author=$assetAuthor }
        $assetLicense=Get-Field $metadataPath "license"
    }
    $assetBase=$file.Name
    if ($assetBase.ToLowerInvariant().EndsWith(".target.gz")) {
        $assetBase=$assetBase.Substring(0,$assetBase.Length - ".target.gz".Length)
    } else {
        $assetBase=[IO.Path]::GetFileNameWithoutExtension($assetBase)
    }
    $pageAsset=$assetMetadataByKey[("$packId|$assetBase").ToLowerInvariant()]
    if ($pageAsset) {
        if (-not $author) { $author=$pageAsset.author }
        if ($pageAsset.license) { $license=$pageAsset.license }
    }
    if ($assetLicense) { $license=$assetLicense }
    $previewPath=Get-Preview $file
    $entries += [pscustomobject]@{
        id=($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]','-')
        name=$file.BaseName
        category=$category
        relativePath=$relative
        format=$ext.TrimStart('.')
        packId=$packId
        source=$source
        sourcePage=$sourcePage
        author=$author
        license=$license
        assetSourceUrl=if ($pageAsset) { $pageAsset.sourceUrl } else { "" }
        thumbnailSourceUrl=if ($pageAsset) { $pageAsset.thumbnailUrl } else { "" }
        sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes=$file.Length
        thumbnailPath=$previewPath
        previewStatus=if ($previewPath) { "source-thumbnail" } else { "model-render-pending" }
        compatibility="unverified"
    }
}
$document=[ordered]@{
    schemaVersion=1
    generatedUtc=[DateTime]::UtcNow.ToString("o")
    assetRoot="assets/makehuman"
    categories=@("Shape","Skin","Cloth","Hair","鞋子","配饰")
    totalAssets=$entries.Count
    entries=$entries
}
$document | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host ("Indexed {0} assets into {1}" -f $entries.Count,$OutputPath)
Write-Host "Every entry records its source, license, SHA-256, file path, thumbnail status and unverified compatibility state."
) {
                    $category=Get-Category $Matches[1] $ext
                } else {
                    $category=$packRecord.category
                }
                if ($license -match '^CC-BY') { $attributionStatus="author-review-required" }
            }
        }
    } elseif ($relative -match '^mh2-community-packs/([^/]+)/') {
        if ($mh2Manifest) {
            $mh2Pack=$mh2Manifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($mh2Pack) {
                $license=$mh2Pack.license
                $source="MakeHuman 2 curated PBR community repository"
                $sourcePage=("https://github.com/" + $mh2Pack.repository)
                $author=$mh2Pack.author
                $attributionStatus=$mh2Pack.attributionStatus
                if ($mh2Pack.category -eq "Mixed" -and $relative -match '^mh2-community-packs/[^/]+/(.+)$') {
                    $category=Get-Category $Matches[1] $ext
                } else {
                    $category=$mh2Pack.category
                }
            }
        }
    } elseif ($relative -match '^packs/([^/]+)/') {
        if ($legacyManifest) {
            $legacyPack=$legacyManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($legacyPack) {
                $license=$legacyPack.license; $source="MakeHuman Community"; $sourcePage=$legacyPack.url
            }
        }
    } elseif ($relative -match '^mpfb2/') {
        $license="CC0-1.0"; $source="MPFB2"; $sourcePage="https://github.com/makehumancommunity/mpfb2"
    } elseif ($relative -match '^morphs/') {
        $license="CC0-1.0"; $source="MakeHuman Community"; $sourcePage="https://github.com/makehumancommunity/makehuman"
    }
    $assetLicense=""
    if ($ext -in @(".mhclo",".proxy",".mhmat",".target")) {
        $assetAuthor=Get-Field $metadataPath "author"
        if (-not $assetAuthor) { $assetAuthor=Get-Field $metadataPath "authors" }
        if ($assetAuthor) {
            $author=$assetAuthor
            $attributionStatus="asset-author-embedded"
        }
        $assetLicense=Get-Field $metadataPath "license"
    }
    $assetBase=$file.Name
    if ($assetBase.ToLowerInvariant().EndsWith(".target.gz")) {
        $assetBase=$assetBase.Substring(0,$assetBase.Length - ".target.gz".Length)
    } else {
        $assetBase=[IO.Path]::GetFileNameWithoutExtension($assetBase)
    }
    $pageAsset=$assetMetadataByKey[("$packId|$assetBase").ToLowerInvariant()]
    if ($pageAsset) {
        if (-not $author) { $author=$pageAsset.author }
        if ($pageAsset.license) { $license=$pageAsset.license }
        if ($pageAsset.author) { $attributionStatus="asset-author-from-source-page" }
    }
    if ($assetLicense) { $license=$assetLicense }
    if ($license -match '^CC-BY' -and -not $author) { $attributionStatus="author-review-required" }
    $previewPath=Get-Preview $file
    $entries += [pscustomobject]@{
        id=($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]','-')
        name=$file.BaseName
        category=$category
        relativePath=$relative
        format=$ext.TrimStart('.')
        packId=$packId
        source=$source
        sourcePage=$sourcePage
        author=$author
        license=$license
        attributionStatus=$attributionStatus
        assetSourceUrl=if ($pageAsset) { $pageAsset.sourceUrl } else { "" }
        thumbnailSourceUrl=if ($pageAsset) { $pageAsset.thumbnailUrl } else { "" }
        sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes=$file.Length
        thumbnailPath=$previewPath
        previewStatus=if ($previewPath) { "source-thumbnail" } else { "model-render-pending" }
        compatibility="unverified"
    }
}
$document=[ordered]@{
    schemaVersion=1
    generatedUtc=[DateTime]::UtcNow.ToString("o")
    assetRoot="assets/makehuman"
    categories=@("Shape","Skin","Cloth","Hair","鞋子","配饰")
    totalAssets=$entries.Count
    entries=$entries
}
$document | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host ("Indexed {0} assets into {1}" -f $entries.Count,$OutputPath)
Write-Host "Every entry records its source, license, SHA-256, file path, thumbnail status and unverified compatibility state."
) {
                    $category=Get-Category $Matches[1] $ext
                } else {
                    $category=$mh2Pack.category
                }
            }
        }
    } elseif ($relative -match '^packs/([^/]+)/') {
        if ($legacyManifest) {
            $legacyPack=$legacyManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($legacyPack) {
                $license=$legacyPack.license; $source="MakeHuman Community"; $sourcePage=$legacyPack.url
            }
        }
    } elseif ($relative -match '^mpfb2/') {
        $license="CC0-1.0"; $source="MPFB2"; $sourcePage="https://github.com/makehumancommunity/mpfb2"
    } elseif ($relative -match '^morphs/') {
        $license="CC0-1.0"; $source="MakeHuman Community"; $sourcePage="https://github.com/makehumancommunity/makehuman"
    }
    $assetLicense=""
    if ($ext -in @(".mhclo",".proxy",".mhmat",".target")) {
        $assetAuthor=Get-Field $metadataPath "author"
        if (-not $assetAuthor) { $assetAuthor=Get-Field $metadataPath "authors" }
        if ($assetAuthor) { $author=$assetAuthor }
        $assetLicense=Get-Field $metadataPath "license"
    }
    $assetBase=$file.Name
    if ($assetBase.ToLowerInvariant().EndsWith(".target.gz")) {
        $assetBase=$assetBase.Substring(0,$assetBase.Length - ".target.gz".Length)
    } else {
        $assetBase=[IO.Path]::GetFileNameWithoutExtension($assetBase)
    }
    $pageAsset=$assetMetadataByKey[("$packId|$assetBase").ToLowerInvariant()]
    if ($pageAsset) {
        if (-not $author) { $author=$pageAsset.author }
        if ($pageAsset.license) { $license=$pageAsset.license }
    }
    if ($assetLicense) { $license=$assetLicense }
    $previewPath=Get-Preview $file
    $entries += [pscustomobject]@{
        id=($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]','-')
        name=$file.BaseName
        category=$category
        relativePath=$relative
        format=$ext.TrimStart('.')
        packId=$packId
        source=$source
        sourcePage=$sourcePage
        author=$author
        license=$license
        assetSourceUrl=if ($pageAsset) { $pageAsset.sourceUrl } else { "" }
        thumbnailSourceUrl=if ($pageAsset) { $pageAsset.thumbnailUrl } else { "" }
        sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes=$file.Length
        thumbnailPath=$previewPath
        previewStatus=if ($previewPath) { "source-thumbnail" } else { "model-render-pending" }
        compatibility="unverified"
    }
}
$document=[ordered]@{
    schemaVersion=1
    generatedUtc=[DateTime]::UtcNow.ToString("o")
    assetRoot="assets/makehuman"
    categories=@("Shape","Skin","Cloth","Hair","鞋子","配饰")
    totalAssets=$entries.Count
    entries=$entries
}
$document | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host ("Indexed {0} assets into {1}" -f $entries.Count,$OutputPath)
Write-Host "Every entry records its source, license, SHA-256, file path, thumbnail status and unverified compatibility state."
