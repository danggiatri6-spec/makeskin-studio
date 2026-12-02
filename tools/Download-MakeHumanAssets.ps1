param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [switch]$IncludeFemaleSkins = $true,
    [switch]$IncludeMaleSkins = $true,
    [switch]$IncludeSystemAssets = $true
)

$ErrorActionPreference = "Stop"
$InstallRoot = [System.IO.Path]::GetFullPath($InstallRoot)
$DownloadRoot = Join-Path $env:TEMP "MakeSkinStudio-MakeHuman-Downloads"
New-Item -ItemType Directory -Force -Path $InstallRoot, $DownloadRoot | Out-Null

$packs = @()
if ($IncludeSystemAssets) {
    $packs += @{
        Name = "makehuman_system_assets"
        Url = "https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip"
    }
}
if ($IncludeFemaleSkins) {
    $packs += @{
        Name = "skins01"
        Url = "https://files.makehumancommunity.org/asset_packs/skins01/skins01_cc0.zip"
    }
}
if ($IncludeMaleSkins) {
    $packs += @{
        Name = "skins02"
        Url = "https://files.makehumancommunity.org/asset_packs/skins02/skins02_cc0.zip"
    }
}

foreach ($pack in $packs) {
    $zip = Join-Path $DownloadRoot ($pack.Name + ".zip")
    $extract = Join-Path $DownloadRoot $pack.Name
    if (-not (Test-Path $zip)) {
        Write-Host "Downloading $($pack.Name)..."
        Invoke-WebRequest -Uri $pack.Url -OutFile $zip
    }
    if (-not (Test-Path $extract)) {
        New-Item -ItemType Directory -Force -Path $extract | Out-Null
        Write-Host "Extracting $($pack.Name)..."
        Expand-Archive -LiteralPath $zip -DestinationPath $extract -Force
    }

    foreach ($category in @("skins", "proxymeshes", "eyes", "teeth", "hair", "eyebrows", "eyelashes")) {
        Get-ChildItem -LiteralPath $extract -Directory -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -eq $category } |
            ForEach-Object {
                $destination = Join-Path $InstallRoot $category
                New-Item -ItemType Directory -Force -Path $destination | Out-Null
                Copy-Item -Path (Join-Path $_.FullName "*") -Destination $destination -Recurse -Force
            }
    }
}

$modelDir = Join-Path $InstallRoot "models"
New-Item -ItemType Directory -Force -Path $modelDir | Out-Null
$modelUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/3dobjs/base.obj"
$modelPath = Join-Path $modelDir "makehuman_base_reference.obj"
if (-not (Test-Path $modelPath)) {
    Write-Host "Downloading MakeHuman base mesh..."
    Invoke-WebRequest -Uri $modelUrl -OutFile $modelPath
}

$materialDir = Join-Path $InstallRoot "materials"
New-Item -ItemType Directory -Force -Path $materialDir | Out-Null
$materialUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/skins/default.mhmat"
Invoke-WebRequest -Uri $materialUrl -OutFile (Join-Path $materialDir "default.mhmat")

$licenseUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/LICENSE.ASSETS.md"
Invoke-WebRequest -Uri $licenseUrl -OutFile (Join-Path $InstallRoot "CC0-LICENSE.txt")

Write-Host ""
Write-Host "MakeHuman CC0 assets installed to: $InstallRoot"
Write-Host "This installer copies assets only; it does not install MakeHuman or Blender."
Write-Host "Inspect the resulting folders before packaging the application."
