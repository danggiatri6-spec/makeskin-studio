[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\\assets\\makehuman"),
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
$manifest = [pscustomobject]@{
    manifestVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman Community"; assetLicense="CC0-1.0"
    licenseFile="CC0-LICENSE.txt"; packs=$packResults
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "download-manifest.json") -Encoding UTF8
Write-Host ""
Write-Host "MakeHuman CC0 assets installed to: $InstallRoot"
Write-Host "Archive hashes and extracted file counts recorded in download-manifest.json."
Write-Host "Original archive paths are preserved so relative OBJ/MHMAT/texture references remain valid."
Write-Host "This script installs assets only; it does not install MakeHuman or Blender."
