[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [switch]$SkipOfficial,
    [switch]$SkipCommunity,
    [switch]$ForceRefresh,
    [switch]$IncludeLegacyCommunity,
    [int]$RetryCount = 3
)
$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$DownloadRoot = Join-Path $env:TEMP "MakeSkinStudio-MakeHuman-Downloads"
$PacksRoot = Join-Path $InstallRoot "packs"
New-Item -ItemType Directory -Force -Path $InstallRoot, $DownloadRoot, $PacksRoot | Out-Null
$officialIndex = "https://static.makehumancommunity.org/assets/assetpacks/"
$communityRepo = "https://github.com/Makehuman-2/MH2_Asset_Repository_CC-By"
$communityIndexUrl = "https://raw.githubusercontent.com/Makehuman-2/MH2_Asset_Repository_CC-By/main/community_packs.json"
$communityLicenseUrl = "https://raw.githubusercontent.com/Makehuman-2/MH2_Asset_Repository_CC-By/main/License"
$communityCc0Repo = "https://github.com/Makehuman-2/MH2_Asset_Repository_CCO"
$communityCc0IndexUrl = "https://raw.githubusercontent.com/Makehuman-2/MH2_Asset_Repository_CCO/main/community_packs.json"
$communityCc0LicenseUrl = "https://raw.githubusercontent.com/Makehuman-2/MH2_Asset_Repository_CCO/main/LICENSE"

function Get-Text([string]$Url) {
    for ($attempt = 1; $attempt -le $RetryCount; $attempt++) {
        try { return (Invoke-WebRequest -Uri $Url -UseBasicParsing -TimeoutSec 90).Content }
        catch { if ($attempt -eq $RetryCount) { throw }; Start-Sleep -Seconds ([Math]::Min(10, 2 * $attempt)) }
    }
}
function Save-Download([string]$Url, [string]$Path) {
    if ((Test-Path -LiteralPath $Path) -and -not $ForceRefresh) { return }
    $partial = "$Path.partial"
    for ($attempt = 1; $attempt -le $RetryCount; $attempt++) {
        try {
            Invoke-WebRequest -Uri $Url -OutFile $partial -UseBasicParsing -TimeoutSec 600
            if ((Get-Item -LiteralPath $partial).Length -lt 128) { throw "Downloaded archive is unexpectedly small." }
            Move-Item -LiteralPath $partial -Destination $Path -Force
            return
        } catch {
            Remove-Item -LiteralPath $partial -Force -ErrorAction SilentlyContinue
            if ($attempt -eq $RetryCount) { throw }
            Start-Sleep -Seconds ([Math]::Min(15, 3 * $attempt))
        }
    }
}
function Get-SafeId([string]$Value) {
    return ([IO.Path]::GetFileNameWithoutExtension($Value).ToLowerInvariant() -replace '[^a-z0-9._-]', '-')
}
function Get-Relative([string]$Path) {
    $root = $InstallRoot.TrimEnd([char[]]@('\','/'))
    return $Path.Substring($root.Length).TrimStart([char[]]@('\','/')).Replace('\','/')
}
function Get-Category([IO.FileInfo]$File) {
    switch ($File.Extension.ToLowerInvariant()) {
        ".mhclo" { return "clothes" } ".proxy" { return "proxies" }
        ".mhmat" { return "materials" } ".target" { return "targets" }
        ".bvh" { return "poses" } ".obj" { return "mesh" } ".mtl" { return "materials" }
        ".png" { return "textures" } ".jpg" { return "textures" } ".jpeg" { return "textures" }
        ".tga" { return "textures" } ".bmp" { return "textures" } ".json" { return "metadata" }
        default { return "other" }
    }
}
function Get-OfficialPacks {
    $html = Get-Text $officialIndex
    $matches = [regex]::Matches($html, 'href=["'']([^"'']+\.html)["'']')
    $pages = @{}
    foreach ($m in $matches) {
        $href = [Net.WebUtility]::HtmlDecode($m.Groups[1].Value)
        if ($href -match 'assetpacks/([^/]+)\.html$') {
            $slug = $Matches[1]
            if (-not $pages.ContainsKey($slug)) { $pages[$slug] = [Uri]::new([Uri]$officialIndex, $href).AbsoluteUri }
        }
    }
    $result = @()
    foreach ($slug in ($pages.Keys | Sort-Object)) {
        try {
            $page = Get-Text $pages[$slug]
            $zipMatches = [regex]::Matches($page, 'href=["'']([^"'']+\.zip(?:\?[^"'']*)?)["'']', [Text.RegularExpressions.RegexOptions]::IgnoreCase)
            $zipUrl = $null
            foreach ($z in $zipMatches) {
                $candidate = [Uri]::new([Uri]$pages[$slug], [Net.WebUtility]::HtmlDecode($z.Groups[1].Value)).AbsoluteUri
                if ($candidate -match 'files(?:2)?\.makehumancommunity\.org/.+\.zip') { $zipUrl = $candidate; break }
            }
            if (-not $zipUrl) { Write-Warning "No archive link discovered for official pack $slug"; continue }
            $license = if ($zipUrl -match '_cc0\.zip') { "CC0-1.0" } elseif ($zipUrl -match '_cc[_-]?by\.zip') { "CC-BY-4.0" } else { "REVIEW-REQUIRED" }
            $result += [pscustomobject]@{
                id="official-$slug"; name=$slug; source="MakeHuman Community official asset pack"
                sourceUrl=$pages[$slug]; url=$zipUrl; license=$license
                licenseUrl="https://static.makehumancommunity.org/assets/assetpacks/"
                author="See per-asset metadata on official pack page"; kind="official"
            }
        } catch { Write-Warning "Could not inspect official pack $slug : $_" }
    }
    return $result
}
function Get-CommunityCc0Packs {
    $index = Get-Text $communityCc0IndexUrl | ConvertFrom-Json
    $result = @()
    foreach ($property in $index.packs.PSObject.Properties) {
        $filename = $property.Name; $meta = $property.Value
        # Prefer updated HM08/PBR archives; legacy originals are opt-in.
        if (-not $IncludeLegacyCommunity -and $filename -match '^legacy[-_]') { continue }
        $url = [string]$meta.url
        if ($url -notmatch '^https?://') { $url = 'https://github.com/' + $url }
        $result += [pscustomobject]@{
            id=('community-cc0-' + (Get-SafeId $filename)); name=[string]$meta.descr
            source='MakeHuman 2 community CC0 asset repository'; sourceUrl=$communityCc0Repo
            url=$url; license='CC0-1.0'; licenseUrl=($communityCc0Repo + '/blob/main/LICENSE')
            author='See pack metadata and included credits'; kind='community-cc0'
            archive=$filename; base=[string]$meta.base; assetType=($meta.type -join ',')
            thumbnail=[string]$meta.thumb
        }
    }
    return $result
}
function Get-CommunityPacks {
    $index = Get-Text $communityIndexUrl | ConvertFrom-Json
    $result = @()
    foreach ($property in $index.packs.PSObject.Properties) {
        $filename = $property.Name; $meta = $property.Value
        # Prefer community-maintained HM08/PBR revisions. Legacy originals remain
        # opt-in because many have superseding PBR packs and older material setups.
        if (-not $IncludeLegacyCommunity -and $filename -match '^legacy[-_]') { continue }
        $url = [string]$meta.url
        if ($url -notmatch '^https?://') { $url = "https://github.com/$url" }
        $result += [pscustomobject]@{
            id=("community-ccby-" + (Get-SafeId $filename)); name=[string]$meta.descr
            source="MakeHuman 2 community CC-BY asset repository"; sourceUrl=$communityRepo
            url=$url; license="CC-BY-4.0"; licenseUrl="$communityRepo/blob/main/License"
            author="See pack metadata and included credits"; kind="community"
            archive=$filename; base=[string]$meta.base; assetType=($meta.type -join ",")
            thumbnail=[string]$meta.thumb
        }
    }
    return $result
}
$packDefinitions = @()
if (-not $SkipOfficial) { $packDefinitions += @(Get-OfficialPacks) }
if (-not $SkipCommunity) { $packDefinitions += @(Get-CommunityCc0Packs); $packDefinitions += @(Get-CommunityPacks) }
if ($packDefinitions.Count -eq 0) { throw "No asset sources selected." }
$packResults = @(); $failures = @()
foreach ($pack in $packDefinitions) {
    $archiveName = if ($pack.archive) { $pack.archive } else { ($pack.id + ".zip") }
    $archive = Join-Path $DownloadRoot $archiveName
    $destination = Join-Path $PacksRoot $pack.id
    try {
        Write-Host "[$($pack.kind)] $($pack.name)"
        Save-Download -Url $pack.url -Path $archive
        $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
        $extractMarker = Join-Path $destination ".makeskin-extracted.json"
        if ($ForceRefresh -or -not (Test-Path -LiteralPath $extractMarker)) {
            if (Test-Path -LiteralPath $destination) { Remove-Item -LiteralPath $destination -Recurse -Force }
            New-Item -ItemType Directory -Force -Path $destination | Out-Null
            Expand-Archive -LiteralPath $archive -DestinationPath $destination -Force
            [pscustomobject]@{ archive=$archiveName; sha256=$hash; extractedUtc=[DateTime]::UtcNow.ToString("o") } |
                ConvertTo-Json | Set-Content -LiteralPath $extractMarker -Encoding UTF8
        }
        $files = @(Get-ChildItem -LiteralPath $destination -File -Recurse)
        $size = ($files | Measure-Object Length -Sum).Sum
        $packResults += [pscustomobject]@{
            id=$pack.id; name=$pack.name; kind=$pack.kind; source=$pack.source
            sourceUrl=$pack.sourceUrl; downloadUrl=$pack.url; license=$pack.license
            licenseUrl=$pack.licenseUrl; author=$pack.author
            archive=$archiveName; archiveSha256=$hash; extractedDirectory=(Get-Relative $destination)
            fileCount=$files.Count; sizeBytes=$size; assetType=$pack.assetType
            base=$pack.base; thumbnail=$pack.thumbnail; status="downloaded"
        }
        Write-Host ("  {0} files; {1:N1} MB" -f $files.Count, ($size / 1MB))
    } catch {
        $failures += [pscustomobject]@{ id=$pack.id; name=$pack.name; url=$pack.url; error=$_.Exception.Message }
        Write-Warning "FAILED $($pack.id): $_"
    }
}
$catalogEntries = @()
foreach ($pack in $packResults) {
    $packPath = Join-Path $InstallRoot $pack.extractedDirectory.Replace('/', [IO.Path]::DirectorySeparatorChar)
    foreach ($file in (Get-ChildItem -LiteralPath $packPath -File -Recurse)) {
        if ($file.Name -eq ".makeskin-extracted.json") { continue }
        $catalogEntries += [pscustomobject]@{
            assetId=("$($pack.id)/" + (Get-Relative $file.FullName))
            name=$file.BaseName; category=(Get-Category $file); extension=$file.Extension.ToLowerInvariant()
            packId=$pack.id; relativePath=(Get-Relative $file.FullName)
            author=$pack.author; sourceUrl=$pack.sourceUrl; license=$pack.license
            licenseUrl=$pack.licenseUrl
            redistributionStatus=if ($pack.license -in @("CC0-1.0","CC-BY-4.0")) { "allowed-with-conditions" } else { "review-required" }
            base=$pack.base; compatibility="not-yet-validated"
        }
    }
}
[pscustomobject]@{
    schemaVersion=2; generatedUtc=[DateTime]::UtcNow.ToString("o")
    project="MakeSkin Studio"; sourcePolicy="official-and-community"
    packCount=$packResults.Count; failedPackCount=$failures.Count; packs=$packResults; failures=$failures
} | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath (Join-Path $InstallRoot "download-manifest.json") -Encoding UTF8
[pscustomobject]@{ schemaVersion=2; generatedUtc=[DateTime]::UtcNow.ToString("o"); entryCount=$catalogEntries.Count; entries=$catalogEntries } |
    ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $InstallRoot "asset-catalog.json") -Encoding UTF8
if (-not $SkipCommunity) {
    try { Get-Text $communityLicenseUrl | Set-Content -LiteralPath (Join-Path $InstallRoot "LICENSE-MakeHuman-Community-CC-BY-4.0.txt") -Encoding UTF8 }
    catch { Write-Warning "Could not save community CC-BY license: $_" }
    try { Get-Text $communityCc0LicenseUrl | Set-Content -LiteralPath (Join-Path $InstallRoot "LICENSE-MakeHuman-Community-CC0-1.0.txt") -Encoding UTF8 }
    catch { Write-Warning "Could not save community CC0 license: $_" }
}
@"
MakeSkin Studio asset library

Assets are redistributed under their own licenses. Consult download-manifest.json and
asset-catalog.json for each pack's source, license, author metadata and download URL.
CC0 assets may be used without attribution. CC-BY assets require appropriate credit,
a link to the license, and an indication of modifications. Unknown licenses are not
silently treated as CC0.

Compatibility remains not-yet-validated until an asset passes format and preview checks.
"@ | Set-Content -LiteralPath (Join-Path $InstallRoot "ASSET-LICENSE-NOTICE.txt") -Encoding UTF8
Write-Host ""
Write-Host ("Finished: {0} packs downloaded, {1} failures, {2} indexed files." -f $packResults.Count, $failures.Count, $catalogEntries.Count)
Write-Host "See download-manifest.json and asset-catalog.json."
if ($failures.Count -gt 0) { exit 2 }
