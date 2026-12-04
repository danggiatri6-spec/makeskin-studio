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

$licensePath = Join-Path $InstallRoot "CC0-LICENSE.txt"
$licenseUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/LICENSE.ASSETS.md"
Invoke-WebRequest -Uri $licenseUrl -OutFile $licensePath
# Stage the official full hm08 base avatar mesh separately from proxy/component meshes.
# This is the default complete head+body preview mesh used at application startup.
$modelsRoot = Join-Path $InstallRoot "models"
New-Item -ItemType Directory -Force -Path $modelsRoot | Out-Null
$baseMeshPath = Join-Path $modelsRoot "makehuman_base_reference.obj"
$baseMeshUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/3dobjs/base.obj"
Write-Host "Downloading official MakeHuman hm08 full base avatar mesh..."
Invoke-WebRequest -Uri $baseMeshUrl -OutFile $baseMeshPath
$baseMeshSha256 = (Get-FileHash -LiteralPath $baseMeshPath -Algorithm SHA256).Hash.ToLowerInvariant()
if (-not (Select-String -LiteralPath $baseMeshPath -Pattern '^# basemesh hm08$' -Quiet)) {
    throw "Downloaded default avatar OBJ does not declare the expected hm08 basemesh."
}
$baseMeshVertexCount = @(Select-String -LiteralPath $baseMeshPath -Pattern '^v\s').Count
if ($baseMeshVertexCount -ne 19158) {
    throw "Downloaded hm08 base avatar vertex count mismatch: $baseMeshVertexCount (expected 19158)."
}
Write-Host "Default full avatar mesh staged: vertices=$baseMeshVertexCount SHA256=$baseMeshSha256"

# Download official CC0 sex-shape targets. They are sparse morphs for this exact hm08 topology.
# Download official CC0 sex-shape targets for the verified hm08 topology.
$genderRoot = Join-Path $InstallRoot "morphs\gender"
New-Item -ItemType Directory -Force -Path $genderRoot | Out-Null
$genderTargets = @()
foreach ($gender in @("female", "male")) {
    $targetName = "caucasian-$gender-young.target"
    $targetUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/targets/macrodetails/$targetName"
    $targetPath = Join-Path $genderRoot $targetName
    Write-Host "Downloading official MakeHuman $gender shape target..."
    Invoke-WebRequest -Uri $targetUrl -OutFile $targetPath
    $targetRows = @(Get-Content -LiteralPath $targetPath | Where-Object {
        $_ -match '^\s*\d+\s+[-+0-9.eE]+\s+[-+0-9.eE]+\s+[-+0-9.eE]+\s*$'
    })
    if ($targetRows.Count -lt 1000) {
        throw "Gender target appears incomplete: $targetName ($($targetRows.Count) rows)."
    }
    $maxIndex = 0
    foreach ($row in $targetRows) {
        $index = [int](($row.Trim() -split '\s+')[0])
        if ($index -gt $maxIndex) { $maxIndex = $index }
    }
    if ($maxIndex -ge $baseMeshVertexCount) {
        throw "Gender target $targetName references vertex $maxIndex outside hm08 topology."
    }
    $targetHash = (Get-FileHash -LiteralPath $targetPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $genderTargets += [pscustomobject]@{
        gender=$gender
        path=("morphs/gender/" + $targetName)
        url=$targetUrl
        sha256=$targetHash
        deltaCount=$targetRows.Count
        maxVertexIndex=$maxIndex
        basemesh="hm08"
        license="CC0-1.0"
    }
    Write-Host "  validated $gender target: deltas=$($targetRows.Count), maxVertex=$maxIndex"
}
$manifest = [pscustomobject]@{
    manifestVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman Community"; assetLicense="CC0-1.0"
    licenseFile="CC0-LICENSE.txt"
    packs=$packResults
    baseMesh=[pscustomobject]@{
        name="MakeHuman hm08 full base avatar"
        path="models/makehuman_base_reference.obj"
        url=$baseMeshUrl
        sha256=$baseMeshSha256
        vertexCount=$baseMeshVertexCount
        license="CC0-1.0"
    }
    genderTargets=$genderTargets
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "download-manifest.json") -Encoding UTF8


# Download the official CC0 hm08 face/body morph targets used by the slider panels.
$targetRoot = Join-Path $InstallRoot "targets"
$targetFiles = @(
    "eyes/l-eye-scale-decr.target", "eyes/l-eye-scale-incr.target",
    "eyes/r-eye-scale-decr.target", "eyes/r-eye-scale-incr.target",
    "eyes/l-eye-height2-decr.target", "eyes/l-eye-height2-incr.target",
    "eyes/r-eye-height2-decr.target", "eyes/r-eye-height2-incr.target",
    "eyes/l-eye-trans-in.target", "eyes/l-eye-trans-out.target",
    "eyes/r-eye-trans-in.target", "eyes/r-eye-trans-out.target",
    "eyes/l-eye-eyefold-down.target", "eyes/l-eye-eyefold-up.target",
    "eyes/r-eye-eyefold-down.target", "eyes/r-eye-eyefold-up.target",
    "nose/nose-width1-decr.target", "nose/nose-width1-incr.target",
    "nose/nose-nostrils-width-decr.target", "nose/nose-nostrils-width-incr.target",
    "nose/nose-point-down.target", "nose/nose-point-up.target",
    "nose/nose-hump-decr.target", "nose/nose-hump-incr.target",
    "mouth/mouth-scale-horiz-decr.target", "mouth/mouth-scale-horiz-incr.target",
    "mouth/mouth-upperlip-volume-decr.target", "mouth/mouth-upperlip-volume-incr.target",
    "mouth/mouth-lowerlip-volume-decr.target", "mouth/mouth-lowerlip-volume-incr.target",
    "mouth/mouth-angles-down.target", "mouth/mouth-angles-up.target",
    "chin/chin-width-decr.target", "chin/chin-width-incr.target",
    "chin/chin-height-decr.target", "chin/chin-height-incr.target",
    "chin/chin-prominent-decr.target", "chin/chin-prominent-incr.target",
    "cheek/l-cheek-bones-decr.target", "cheek/l-cheek-bones-incr.target",
    "cheek/r-cheek-bones-decr.target", "cheek/r-cheek-bones-incr.target",
    "cheek/l-cheek-volume-decr.target", "cheek/l-cheek-volume-incr.target",
    "cheek/r-cheek-volume-decr.target", "cheek/r-cheek-volume-incr.target",
    "forehead/forehead-scale-vert-decr.target", "forehead/forehead-scale-vert-incr.target",
    "ears/l-ear-scale-decr.target", "ears/l-ear-scale-incr.target",
    "ears/r-ear-scale-decr.target", "ears/r-ear-scale-incr.target",
    "macrodetails/universal-female-young-averagemuscle-minweight.target",
    "macrodetails/universal-female-young-averagemuscle-maxweight.target",
    "macrodetails/universal-male-young-averagemuscle-minweight.target",
    "macrodetails/universal-male-young-averagemuscle-maxweight.target",
    "macrodetails/height/female-young-averagemuscle-averageweight-minheight.target",
    "macrodetails/height/female-young-averagemuscle-averageweight-maxheight.target",
    "macrodetails/height/male-young-averagemuscle-averageweight-minheight.target",
    "macrodetails/height/male-young-averagemuscle-averageweight-maxheight.target",
    "torso/torso-scale-horiz-decr.target", "torso/torso-scale-horiz-incr.target",
    "torso/torso-scale-depth-decr.target", "torso/torso-scale-depth-incr.target",
    "hip/hip-waist-down.target", "hip/hip-waist-up.target",
    "stomach/stomach-tone-decr.target", "stomach/stomach-tone-incr.target",
    "hip/hip-scale-horiz-decr.target", "hip/hip-scale-horiz-incr.target",
    "buttocks/buttocks-volume-decr.target", "buttocks/buttocks-volume-incr.target",
    "armslegs/l-upperarm-scale-horiz-decr.target", "armslegs/l-upperarm-scale-horiz-incr.target",
    "armslegs/r-upperarm-scale-horiz-decr.target", "armslegs/r-upperarm-scale-horiz-incr.target",
    "armslegs/l-upperleg-scale-horiz-decr.target", "armslegs/l-upperleg-scale-horiz-incr.target",
    "armslegs/r-upperleg-scale-horiz-decr.target", "armslegs/r-upperleg-scale-horiz-incr.target",
    "armslegs/l-lowerleg-scale-horiz-decr.target", "armslegs/l-lowerleg-scale-horiz-incr.target",
    "armslegs/r-lowerleg-scale-horiz-decr.target", "armslegs/r-lowerleg-scale-horiz-incr.target",
    "measure/measure-shoulder-dist-decr.target", "measure/measure-shoulder-dist-incr.target",
    "measure/measure-neck-circ-decr.target", "measure/measure-neck-circ-incr.target",
    "breast/breast-volume-vert-down.target", "breast/breast-volume-vert-up.target"
)
foreach ($relativeTarget in $targetFiles) {
    $destination = Join-Path $targetRoot ($relativeTarget.Replace("/", [string][IO.Path]::DirectorySeparatorChar))
    $directory = Split-Path -Parent $destination
    New-Item -ItemType Directory -Force -Path $directory | Out-Null
    if (-not (Test-Path -LiteralPath $destination)) {
        $url = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/targets/$relativeTarget"
        Invoke-WebRequest -Uri $url -OutFile $destination
    }
    if ((Get-Item -LiteralPath $destination).Length -lt 20) {
        throw "MakeHuman TARGET download is empty or incomplete: $relativeTarget"
    }
}
Write-Host ("Official hm08 slider targets staged: {0}" -f $targetFiles.Count)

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

    # MakeHuman distributes both newer .proxy and legacy .mhclo component definitions.
    # Index both formats so standard anatomy assets are not silently omitted.
    $proxyFiles = @(Get-ChildItem -LiteralPath $packRoot.FullName -File -Recurse |
        Where-Object { $_.Extension -in @(".proxy", ".mhclo") })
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
