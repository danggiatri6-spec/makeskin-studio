[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [string]$ManifestPath = (Join-Path $PSScriptRoot "..\assets\makehuman\asset-packs-manifest.json"),
    [switch]$SkipCCBY,
    [switch]$Force
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$ManifestPath = [IO.Path]::GetFullPath($ManifestPath)
$DownloadRoot = Join-Path $env:TEMP "MakeSkinStudio-Community-AssetPacks"
$PacksRoot = Join-Path $InstallRoot "community-packs"
New-Item -ItemType Directory -Force -Path $InstallRoot,$DownloadRoot,$PacksRoot | Out-Null
$catalog = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json
$results = @()
foreach ($pack in $catalog.packs) {
    if ($SkipCCBY -and $pack.license -eq "CC-BY") { continue }
    $archive = Join-Path $DownloadRoot ($pack.id + ".zip")
    $destination = Join-Path $PacksRoot $pack.id
    if (-not (Test-Path -LiteralPath $archive)) {
        Write-Host "Downloading $($pack.name) [$($pack.license)]"
        Invoke-WebRequest -Uri $pack.download -OutFile $archive
    }
    $zipInfo = Get-Item -LiteralPath $archive
    if ($zipInfo.Length -lt 1024) { throw "Archive appears invalid or truncated: $($pack.id)" }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::OpenRead($archive)
    try {
        foreach ($entry in $zip.Entries) {
            $normalized = $entry.FullName.Replace([string][char]92, "/")
            if ($normalized.StartsWith("/") -or $normalized -match '(^|/)\.\.(/|$)' -or $normalized -match '^[A-Za-z]:') {
                throw "Unsafe archive path in $($pack.id): $($entry.FullName)"
            }
        }
        if ((Test-Path -LiteralPath $destination) -and -not $Force) {
            Write-Host "Keeping existing pack folder: $destination"
        } else {
            if (Test-Path -LiteralPath $destination) { Remove-Item -LiteralPath $destination -Recurse -Force }
            New-Item -ItemType Directory -Force -Path $destination | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip, $destination)
        }
    } finally { $zip.Dispose() }
    $files = @(Get-ChildItem -LiteralPath $destination -File -Recurse)
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    $results += [pscustomobject]@{
        id=$pack.id; name=$pack.name; category=$pack.category; license=$pack.license
        sourcePage=$pack.page; sourceUrl=$pack.download
        archiveSha256=$hash; archiveBytes=$zipInfo.Length
        installedPath=("community-packs/" + $pack.id); fileCount=$files.Count
        status="downloaded-and-extracted"
    }
    Write-Host ("  {0} files; SHA256 {1}" -f $files.Count,$hash)
}
$report = [ordered]@{
    manifestVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman Community asset packs"
    sourceIndex=$catalog.sourceIndex
    includedPackCount=$results.Count
    packs=$results
}
$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $InstallRoot "community-download-manifest.json") -Encoding UTF8
Write-Host "Community asset packs staged in $PacksRoot"
Write-Host "CC-BY packs retain source-page links and license identifiers for attribution."
