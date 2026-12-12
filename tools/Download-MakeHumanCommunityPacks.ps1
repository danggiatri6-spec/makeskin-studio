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
$assetPageMetadata = @()
foreach ($pack in $catalog.packs) {
    if ($SkipCCBY -and $pack.license -eq "CC-BY") { continue }
    $archive = Join-Path $DownloadRoot ($pack.id + ".zip")
    $destination = Join-Path $PacksRoot $pack.id

    # Resolve the publisher's actual mirror1 URL from the pack page. Archive
    # suffixes are not consistent across the catalog (for example ccby vs cc-by),
    # and functional packs live under a separate /functional/ path.
    $pageHtml = ""
    $downloadUrl = [string]$pack.download
    try {
        $pageResponse = Invoke-WebRequest -Uri $pack.page -TimeoutSec 45 -UseBasicParsing
        $pageHtml = [string]$pageResponse.Content
        $anchorPattern = "(?is)<a\b[^>]*href\s*=\s*['""]([^'""]+)['""][^>]*>(.*?)</a>"
        foreach ($anchor in [regex]::Matches($pageHtml, $anchorPattern)) {
            $label = [Net.WebUtility]::HtmlDecode(($anchor.Groups[2].Value -replace '<[^>]+>', ' ')).Trim()
            $href = [Net.WebUtility]::HtmlDecode($anchor.Groups[1].Value).Trim()
            if ($label -match '^mirror1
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

    # Capture per-asset author/license/source metadata from the official pack page.
    # This is especially important for CC-BY assets, whose authors must be credited.
    $pageAssetRows = @()
    $pageMetadataStatus = "unavailable"
    try {
        if ([string]::IsNullOrWhiteSpace($pageHtml)) {
            $pageResponse = Invoke-WebRequest -Uri $pack.page -TimeoutSec 45 -UseBasicParsing
            $pageHtml = [string]$pageResponse.Content
        }
        $html = $pageHtml
        foreach ($rowMatch in [regex]::Matches($html, '(?is)<tr\b[^>]*>(.*?)</tr>')) {
            $cells = [regex]::Matches($rowMatch.Groups[1].Value, '(?is)<td\b[^>]*>(.*?)</td>')
            if ($cells.Count -lt 6) { continue }
            $assetType = [Net.WebUtility]::HtmlDecode(($cells[0].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $assetName = [Net.WebUtility]::HtmlDecode(($cells[2].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $author = [Net.WebUtility]::HtmlDecode(($cells[3].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $license = [Net.WebUtility]::HtmlDecode(($cells[5].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            if (-not $assetName) { continue }
            $thumbnailMatch = [regex]::Match($cells[1].Groups[1].Value, "href\s*=\s*['""]([^'""]+)['""]", [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
            $sourceMatch = [regex]::Match($cells[4].Groups[1].Value, "href\s*=\s*['""]([^'""]+)['""]", [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
            $pageAssetRows += [pscustomobject]@{
                name=$assetName; assetType=$assetType; author=$author; license=$license
                thumbnailUrl=if ($thumbnailMatch.Success) { [uri]::new([uri]$pack.page,$thumbnailMatch.Groups[1].Value).AbsoluteUri } else { "" }
                sourceUrl=if ($sourceMatch.Success) { [uri]::new([uri]$pack.page,$sourceMatch.Groups[1].Value).AbsoluteUri } else { "" }
            }
        }
        if ($pageAssetRows.Count -gt 0) { $pageMetadataStatus = "captured" }
        elseif ($pack.page) { $pageMetadataStatus = "page-has-no-asset-table" }
    } catch {
        Write-Warning ("Could not read per-asset metadata page for {0}: {1}" -f $pack.id,$_.Exception.Message)
    }
    foreach ($assetRow in $pageAssetRows) {
        $assetPageMetadata += [pscustomobject]@{
            packId=$pack.id; packLicense=$pack.license; packPage=$pack.page
            name=$assetRow.name; assetType=$assetRow.assetType; author=$assetRow.author
            license=$assetRow.license; thumbnailUrl=$assetRow.thumbnailUrl; sourceUrl=$assetRow.sourceUrl
        }
    }

    $results += [pscustomobject]@{
        id=$pack.id; name=$pack.name; category=$pack.category; license=$pack.license
        sourcePage=$pack.page; sourceUrl=$downloadUrl
        archiveSha256=$hash; archiveBytes=$zipInfo.Length
        installedPath=("community-packs/" + $pack.id); fileCount=$files.Count
        assetMetadataCount=$pageAssetRows.Count; assetMetadataStatus=$pageMetadataStatus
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
$assetPageMetadata | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $InstallRoot "asset-pack-metadata.json") -Encoding UTF8
Write-Host "Community asset packs staged in $PacksRoot"
Write-Host "CC-BY packs retain source-page links and license identifiers for attribution."
 -and $href -match 'files\.makehumancommunity\.org') {
                $downloadUrl = ([uri]::new([uri]$pack.page, $href)).AbsoluteUri
                break
            }
        }
    } catch {
        Write-Warning ("Could not resolve publisher mirror for {0}: {1}" -f $pack.id,$_.Exception.Message)
    }
    if ([string]::IsNullOrWhiteSpace($downloadUrl)) {
        throw "No download URL is available for asset pack $($pack.id)."
    }

    if (-not (Test-Path -LiteralPath $archive)) {
        Write-Host "Downloading $($pack.name) [$($pack.license)] from $downloadUrl"
        Invoke-WebRequest -Uri $downloadUrl -OutFile $archive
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

    # Capture per-asset author/license/source metadata from the official pack page.
    # This is especially important for CC-BY assets, whose authors must be credited.
    $pageAssetRows = @()
    $pageMetadataStatus = "unavailable"
    try {
        $pageResponse = Invoke-WebRequest -Uri $pack.page -TimeoutSec 45 -UseBasicParsing
        $html = [string]$pageResponse.Content
        foreach ($rowMatch in [regex]::Matches($html, '(?is)<tr\b[^>]*>(.*?)</tr>')) {
            $cells = [regex]::Matches($rowMatch.Groups[1].Value, '(?is)<td\b[^>]*>(.*?)</td>')
            if ($cells.Count -lt 6) { continue }
            $assetType = [Net.WebUtility]::HtmlDecode(($cells[0].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $assetName = [Net.WebUtility]::HtmlDecode(($cells[2].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $author = [Net.WebUtility]::HtmlDecode(($cells[3].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            $license = [Net.WebUtility]::HtmlDecode(($cells[5].Groups[1].Value -replace '<[^>]+>', ' ')).Trim()
            if (-not $assetName) { continue }
            $thumbnailMatch = [regex]::Match($cells[1].Groups[1].Value, "href\s*=\s*['""]([^'""]+)['""]", [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
            $sourceMatch = [regex]::Match($cells[4].Groups[1].Value, "href\s*=\s*['""]([^'""]+)['""]", [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
            $pageAssetRows += [pscustomobject]@{
                name=$assetName; assetType=$assetType; author=$author; license=$license
                thumbnailUrl=if ($thumbnailMatch.Success) { [uri]::new([uri]$pack.page,$thumbnailMatch.Groups[1].Value).AbsoluteUri } else { "" }
                sourceUrl=if ($sourceMatch.Success) { [uri]::new([uri]$pack.page,$sourceMatch.Groups[1].Value).AbsoluteUri } else { "" }
            }
        }
        if ($pageAssetRows.Count -gt 0) { $pageMetadataStatus = "captured" }
        elseif ($pack.page) { $pageMetadataStatus = "page-has-no-asset-table" }
    } catch {
        Write-Warning ("Could not read per-asset metadata page for {0}: {1}" -f $pack.id,$_.Exception.Message)
    }
    foreach ($assetRow in $pageAssetRows) {
        $assetPageMetadata += [pscustomobject]@{
            packId=$pack.id; packLicense=$pack.license; packPage=$pack.page
            name=$assetRow.name; assetType=$assetRow.assetType; author=$assetRow.author
            license=$assetRow.license; thumbnailUrl=$assetRow.thumbnailUrl; sourceUrl=$assetRow.sourceUrl
        }
    }

    $results += [pscustomobject]@{
        id=$pack.id; name=$pack.name; category=$pack.category; license=$pack.license
        sourcePage=$pack.page; sourceUrl=$pack.download
        archiveSha256=$hash; archiveBytes=$zipInfo.Length
        installedPath=("community-packs/" + $pack.id); fileCount=$files.Count
        assetMetadataCount=$pageAssetRows.Count; assetMetadataStatus=$pageMetadataStatus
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
$assetPageMetadata | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $InstallRoot "asset-pack-metadata.json") -Encoding UTF8
Write-Host "Community asset packs staged in $PacksRoot"
Write-Host "CC-BY packs retain source-page links and license identifiers for attribution."
