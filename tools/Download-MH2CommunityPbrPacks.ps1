[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [switch]$SkipCCBY,
    [switch]$IncludeAGPL,
    [switch]$Force
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$CacheRoot = Join-Path $env:TEMP "MakeSkinStudio-MH2-PBR-Community"
$PackRoot = Join-Path $InstallRoot "mh2-community-packs"
$MetadataRoot = Join-Path $InstallRoot "mh2-community-source"
New-Item -ItemType Directory -Force -Path $InstallRoot,$CacheRoot,$PackRoot,$MetadataRoot | Out-Null

$repositories = @(
    [pscustomobject]@{
        id="mh2-cc0"
        repo="Makehuman-2/MH2_Asset_Repository_CCO"
        tag="CC0"
        license="CC0-1.0"
        licenseFile="LICENSE"
    },
    [pscustomobject]@{
        id="mh2-ccby"
        repo="Makehuman-2/MH2_Asset_Repository_CC-By"
        tag="CC-by"
        license="CC-BY-4.0"
        licenseFile="License"
    }
)

if ($IncludeAGPL) {
    $repositories += [pscustomobject]@{
        id="mh2-agpl"
        repo="Makehuman-2/MH2_Asset_repository_AGPL"
        tag="AGPL"
        license="AGPL-3.0"
        licenseFile="LICENSE"
    }
}

function Get-NormalizedPackKey([string]$Name) {
    $value=[IO.Path]::GetFileNameWithoutExtension($Name).ToLowerInvariant()
    $value=$value -replace '^(legacy-|hm08-)',''
    $value=$value -replace '(_cc0|_cc-by|_cc_by|_pk1|\._pk1)$',''
    return ($value -replace '[^a-z0-9]','')
}
function Get-AssetCategory([string]$Name,$Metadata) {
    $n=$Name.ToLowerInvariant()
    $types=@()
    if ($null -ne $Metadata -and $null -ne $Metadata.type) { $types=@($Metadata.type) }
    if ($n -match '(shoe|footwear|boot|sandal)') { return "鞋子" }
    if ($types.Count -gt 1) { return "Mixed" }
    if ($n -match '(dress|costume|maid|vader|wonder_woman|poison_ivy|medical|triathlon|tennis|conductor|riding|viking|crude|football|scuba|superhero|goddess|zombie|disco)') { return "Cloth" }
    if ($n -match '(hair|eyebrow|eyelash|beard|moustache)') { return "Hair" }
    if ($n -match '(skin|eye|target|morph|pose|rig|expression|proxy)') {
        if ($n -match '(skin|eye)') { return "Skin" }
        return "Shape"
    }
    if ($n -match '(jewel|glasses|accessor|body_pk|mindfronts_body|nail)') { return "配饰" }
    $typeText=($types -join ' ').ToLowerInvariant()
    if ($typeText -match '(hair|eyebrow|eyelash)') { return "Hair" }
    if ($typeText -match '(skin|eyes)') { return "Skin" }
    if ($typeText -match '(target|rig|pose|expression|proxy)') { return "Shape" }
    if ($typeText -match '(clothes|clothing)') { return "Cloth" }
    return "配饰"
}
function Get-AuthorFromDescription([string]$Description) {
    if ($Description -match '^\s*([^:]{2,40}):\s') { return $Matches[1].Trim() }
    return ""
}
function Get-MetadataForAsset($Map,[string]$AssetName) {
    $key=Get-NormalizedPackKey $AssetName
    foreach ($entry in $Map.PSObject.Properties) {
        if ((Get-NormalizedPackKey $entry.Name) -eq $key) { return $entry.Value }
    }
    return $null
}

$results=@()
foreach ($repository in $repositories) {
    if ($SkipCCBY -and $repository.license -eq "CC-BY-4.0") { continue }

    $headers=@{ "User-Agent"="MakeSkinStudio-AssetLibrary"; "Accept"="application/vnd.github+json" }
    $manifestUrl="https://raw.githubusercontent.com/$($repository.repo)/main/community_packs.json"
    $sourceManifest=Invoke-RestMethod -Uri $manifestUrl -Headers $headers -TimeoutSec 60
    $metadataMap=$sourceManifest.packs

    $releaseUrl="https://api.github.com/repos/$($repository.repo)/releases/tags/$($repository.tag)"
    $release=Invoke-RestMethod -Uri $releaseUrl -Headers $headers -TimeoutSec 60
    $releaseAssets=@($release.assets | Where-Object {
        $_.name -like "hm08-*.zip" -and $_.state -eq "uploaded"
    })
    if ($releaseAssets.Count -eq 0) {
        throw "No modern hm08 PBR archives found in $($repository.repo) release $($repository.tag)."
    }

    $repoMetadata=Join-Path $MetadataRoot $repository.id
    New-Item -ItemType Directory -Force -Path $repoMetadata | Out-Null
    $sourceManifest | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $repoMetadata "community_packs.json") -Encoding UTF8
    Invoke-WebRequest -Uri "https://raw.githubusercontent.com/$($repository.repo)/main/$($repository.licenseFile)" -Headers $headers -OutFile (Join-Path $repoMetadata "LICENSE") -TimeoutSec 60

    foreach ($asset in $releaseAssets) {
        $metadata=Get-MetadataForAsset $metadataMap $asset.name
        $description=""
        if ($null -ne $metadata) { $description=[string]$metadata.descr }
        $author=Get-AuthorFromDescription $description
        $category=Get-AssetCategory $asset.name $metadata
        $id=$repository.id + "__" + ([IO.Path]::GetFileNameWithoutExtension($asset.name) -replace '[^A-Za-z0-9._-]','_')
        $archive=Join-Path $CacheRoot $asset.name
        $destination=Join-Path $PackRoot $id

        if (-not (Test-Path -LiteralPath $archive)) {
            Write-Host ("Downloading {0} ({1:N1} MB)" -f $asset.name,($asset.size/1MB))
            Invoke-WebRequest -Uri $asset.browser_download_url -Headers $headers -OutFile $archive -TimeoutSec 900
        }
        $actual=(Get-Item -LiteralPath $archive).Length
        if ($actual -ne [int64]$asset.size) {
            throw "Archive size mismatch for $($asset.name): expected $($asset.size), received $actual."
        }

        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zip=[IO.Compression.ZipFile]::OpenRead($archive)
        try {
            foreach ($entry in $zip.Entries) {
                $normalized=$entry.FullName.Replace([string][char]92,"/")
                if ($normalized.StartsWith("/") -or $normalized -match '(^|/)\.\.(/|$)' -or $normalized -match '^[A-Za-z]:') {
                    throw "Unsafe archive path in $($asset.name): $($entry.FullName)"
                }
            }
            if ((Test-Path -LiteralPath $destination) -and -not $Force) {
                Write-Host "Keeping existing pack folder: $destination"
            } else {
                if (Test-Path -LiteralPath $destination) { Remove-Item -LiteralPath $destination -Recurse -Force }
                New-Item -ItemType Directory -Force -Path $destination | Out-Null
                [IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip,$destination)
            }
        } finally { $zip.Dispose() }

        $results += [pscustomobject]@{
            id=$id
            archive=$asset.name
            description=$description
            author=$author
            license=$repository.license
            category=$category
            repository=$repository.repo
            sourceUrl=$asset.browser_download_url
            sourceManifestUrl=$manifestUrl
            releaseTarget=$release.target_commitish
            archiveSha256=(Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
            archiveBytes=$actual
            installedPath=("mh2-community-packs/" + $id)
            status="downloaded-and-extracted"
            attributionStatus=if ($repository.license -eq "CC0-1.0") { "CC0" } elseif ($author) { "pack-author-from-source-description" } else { "inspect-embedded-asset-author-fields" }
        }
    }
}

$report=[ordered]@{
    schemaVersion=1
    generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman 2 curated PBR community asset repositories"
    includedPackCount=$results.Count
    repositories=@($repositories | Where-Object { -not ($SkipCCBY -and $_.license -eq "CC-BY-4.0") })
    packs=$results
}
$report | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath (Join-Path $InstallRoot "mh2-community-download-manifest.json") -Encoding UTF8
Write-Host ("Staged {0} modern PBR community archives in {1}" -f $results.Count,$PackRoot)
