[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [string]$WebLibraryRoot = (Join-Path $PSScriptRoot "..\web\public\library\makehuman")
)
$ErrorActionPreference = "Stop"
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$WebLibraryRoot = [IO.Path]::GetFullPath($WebLibraryRoot)
$manifestPath = Join-Path $InstallRoot "download-manifest.json"
$skinCatalogPath = Join-Path $InstallRoot "skin-catalog.json"
if (-not (Test-Path $manifestPath)) { throw "Missing download manifest. Run tools/Download-MakeHumanAssets.ps1 first." }
if (-not (Test-Path $skinCatalogPath)) { throw "Missing skin catalog. Run tools/Download-MakeHumanAssets.ps1 first." }

$manifest = Get-Content -Raw -LiteralPath $manifestPath | ConvertFrom-Json
$skinCatalog = Get-Content -Raw -LiteralPath $skinCatalogPath | ConvertFrom-Json
New-Item -ItemType Directory -Force -Path $WebLibraryRoot | Out-Null

foreach ($pack in $manifest.packs) {
    $source = Join-Path $InstallRoot $pack.extractedDirectory
    if (-not (Test-Path $source)) { throw "Missing extracted pack directory: $source" }
    $destination = Join-Path $WebLibraryRoot $pack.extractedDirectory
    $parent = Split-Path -Parent $destination
    New-Item -ItemType Directory -Force -Path $parent | Out-Null
    if (Test-Path $destination) { Remove-Item -LiteralPath $destination -Recurse -Force }
    Copy-Item -LiteralPath $source -Destination $destination -Recurse
}

$skins = @()
foreach ($entry in $skinCatalog.entries) {
    if (-not $entry.textureExists -or [string]::IsNullOrWhiteSpace($entry.texturePath)) { continue }
    $texture = Join-Path $InstallRoot ($entry.texturePath.Replace("/", [IO.Path]::DirectorySeparatorChar))
    $material = Join-Path $InstallRoot ($entry.materialPath.Replace("/", [IO.Path]::DirectorySeparatorChar))
    if (-not (Test-Path $texture) -or -not (Test-Path $material)) { continue }
    $skins += [pscustomobject]@{
        id = $entry.id
        name = $entry.name
        packId = $entry.packId
        textureUrl = "makehuman/" + $entry.texturePath.Replace("\", "/")
        materialUrl = "makehuman/" + $entry.materialPath.Replace("\", "/")
        license = $entry.license
        uvCompatibility = $entry.uvCompatibility
    }
}
$published = [pscustomobject]@{
    schemaVersion = 1
    generatedUtc = [DateTime]::UtcNow.ToString("o")
    provider = "MakeHuman Community"
    license = "CC0-1.0"
    sourceManifest = "assets/makehuman/download-manifest.json"
    packCount = @($manifest.packs).Count
    skinCount = $skins.Count
    skins = $skins
}
$published | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $WebLibraryRoot "installed-catalog.json") -Encoding UTF8
Write-Host ("Published {0} packs and {1} skin materials to {2}" -f $published.packCount, $published.skinCount, $WebLibraryRoot)
Write-Host "The copied binary assets are intentionally git-ignored; publish this directory to a static asset host/CDN for production."
