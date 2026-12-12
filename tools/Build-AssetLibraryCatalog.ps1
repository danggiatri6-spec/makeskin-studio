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
    $p=$Relative.ToLowerInvariant().Replace("\\","/")
    if ($p -match '(^|/)(shoes?|boots?|sandals?)(/|_|\.)' -or $p -match '(shoe|boot|sandal)') { return "鞋子" }
    if ($p -match '(hair|eyebrow|eyelash|beard|moustache)') { return "Hair" }
    if ($p -match '(skin|skins|eye_material|eyematerial|teeth|tongue)') { return "Skin" }
    if ($p -match '(cloth|clothes|dress|shirt|pants|skirt|suit|underwear|glove|sock)') { return "Cloth" }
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
# Load the pack manifest once; parsing it for every asset is needlessly expensive.
$packManifestPath=Join-Path $AssetRoot "asset-packs-manifest.json"
$packManifest=$null
if (Test-Path -LiteralPath $packManifestPath) {
    $packManifest=Get-Content -LiteralPath $packManifestPath -Raw | ConvertFrom-Json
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
    elseif ($relative -match '^mpfb2/') { $packId="mpfb2-shape-targets" }
    $license="CC0-1.0"
    $source="MakeHuman Community"
    $sourcePage="https://www.makehumancommunity.org/"
    if ($packId) {
        if ($packManifest) {
            $pack=$packManifest.packs | Where-Object id -eq $packId | Select-Object -First 1
            if ($pack) { $license=$pack.license; $sourcePage=$pack.page }
        }
        if ($packId -match '^makehuman-') {
            $sourcePage="https://github.com/makehumancommunity/makehuman"
        }
    }
    $author=""
    $assetLicense=""
    if ($ext -in @(".mhclo",".proxy",".mhmat",".target")) {
        $author=Get-Field $metadataPath "author"
        if (-not $author) { $author=Get-Field $metadataPath "authors" }
        $assetLicense=Get-Field $metadataPath "license"
    }
    if ($assetLicense) { $license=$assetLicense }
    $entries += [pscustomobject]@{
        id=($relative.ToLowerInvariant() -replace '[^a-z0-9/._-]','-')
        name=$file.BaseName
        category=(Get-Category $relative $ext)
        relativePath=$relative
        format=$ext.TrimStart('.')
        packId=$packId
        source=$source
        sourcePage=$sourcePage
        author=$author
        license=$license
        sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        bytes=$file.Length
        thumbnailPath=(Get-Preview $file)
        previewStatus=if (Get-Preview $file) { "source-thumbnail" } else { "model-render-pending" }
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
