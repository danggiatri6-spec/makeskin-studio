[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "..\assets\makehuman"),
    [switch]$SkipFemaleSkins,
    [switch]$SkipMaleSkins,
    [switch]$SkipSystemAssets,
    [hashtable]$ExpectedSha256 = @{}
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

function Test-ArchiveStructure([string]$ArchivePath) {
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::OpenRead($ArchivePath)
    try {
        $seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
        $fileCount = 0
        $totalBytes = [int64]0
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName.Replace("\", "/")
            if ([string]::IsNullOrWhiteSpace($name) -or $name.StartsWith("/") -or $name -match "^[A-Za-z]:" -or $name.StartsWith("//")) {
                throw "Archive contains an absolute or empty entry path: '$($entry.FullName)'"
            }
            $isDirectory = $name.EndsWith("/")
            $segments = @($name.Split("/"))
            foreach ($segment in $segments) {
                if ($segment -eq "" -and $isDirectory -and $segment -eq $segments[-1]) { continue }
                if ([string]::IsNullOrEmpty($segment) -or $segment -eq ".." -or $segment -eq "." -or $segment.Contains(":") -or $segment.EndsWith(".") -or $segment.EndsWith(" ")) {
                    throw "Archive contains an unsafe path segment: '$($entry.FullName)'"
                }
                if ($segment -match '[<>:"|?*\x00-\x1F]' -or $segment -match '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\..*)?$') {
                    throw "Archive contains a Windows-invalid path segment: '$($entry.FullName)'"
                }
            }
            $normalized = $name.TrimEnd("/")
            if (-not $seen.Add($normalized)) {
                throw "Archive contains duplicate/case-colliding paths: '$normalized'"
            }
            $unixType = ($entry.ExternalAttributes -shr 16) -band 0xF000
            if ($unixType -eq 0xA000 -or ($entry.ExternalAttributes -band 0x400) -ne 0) {
                throw "Archive contains a link or reparse-point entry: '$($entry.FullName)'"
            }
            if (-not $isDirectory) {
                $fileCount++
                $totalBytes += [int64]$entry.Length
                if ($entry.Length -gt 1GB -or $totalBytes -gt 4GB) {
                    throw "Archive exceeds the configured extraction size limits."
                }
            }
        }
        if ($fileCount -eq 0 -or $archive.Entries.Count -gt 100000) {
            throw "Archive is empty or contains too many entries."
        }
    } finally {
        $archive.Dispose()
    }
}

function Expand-SafeArchive([string]$ArchivePath, [string]$DestinationPath) {
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $root = [System.IO.Path]::GetFullPath($DestinationPath).TrimEnd([char[]]@([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar))
    $rootPrefix = $root + [IO.Path]::DirectorySeparatorChar
    $archive = [System.IO.Compression.ZipFile]::OpenRead($ArchivePath)
    $actualTotalBytes = [int64]0
    try {
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName.Replace("\", "/")
            $relative = $name.Replace("/", [IO.Path]::DirectorySeparatorChar)
            $target = [System.IO.Path]::GetFullPath((Join-Path $root $relative))
            if (-not $target.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
                throw "Archive entry escapes the extraction directory: '$($entry.FullName)'"
            }
            if ($name.EndsWith("/")) {
                New-Item -ItemType Directory -Force -Path $target | Out-Null
                continue
            }
            $parent = [IO.Path]::GetDirectoryName($target)
            New-Item -ItemType Directory -Force -Path $parent | Out-Null
            $inputStream = $entry.Open()
            try {
                $outputStream = [IO.File]::Open($target, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
                try {
                    $buffer = New-Object byte[] 81920
                    $actualEntryBytes = [int64]0
                    while (($read = $inputStream.Read($buffer, 0, $buffer.Length)) -gt 0) {
                        $actualEntryBytes += $read
                        $actualTotalBytes += $read
                        if ($actualEntryBytes -gt 1GB -or $actualTotalBytes -gt 4GB) {
                            throw "Archive expanded beyond the configured extraction size limits."
                        }
                        $outputStream.Write($buffer, 0, $read)
                    }
                } finally {
                    $outputStream.Dispose()
                }
            } finally {
                $inputStream.Dispose()
            }
        }
    } finally {
        $archive.Dispose()
    }
}

$packResults = @()
foreach ($pack in $packs) {
    $zip = Join-Path $DownloadRoot $pack.File
    $downloadTemp = $zip + ".download"
    $expected = $null
    if ($ExpectedSha256.ContainsKey($pack.Id)) {
        $expected = ([string]$ExpectedSha256[$pack.Id]).ToLowerInvariant()
        if ($expected -notmatch '^[0-9a-f]{64}$') { throw "ExpectedSha256[$($pack.Id)] must be a 64-character SHA-256 hex digest." }
    }

    $archiveReady = $false
    if (Test-Path -LiteralPath $zip -PathType Leaf) {
        try {
            Test-ArchiveStructure -ArchivePath $zip
            $cachedHash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($expected -and $cachedHash -ne $expected) { throw "Cached archive SHA-256 does not match the caller-supplied pin." }
            $archiveReady = $true
            Write-Host "Using validated cached archive: $zip"
        } catch {
            Write-Warning "Cached archive rejected; downloading again: $($_.Exception.Message)"
            Remove-Item -LiteralPath $zip -Force
        }
    }
    if (-not $archiveReady) {
        if (Test-Path -LiteralPath $downloadTemp) { Remove-Item -LiteralPath $downloadTemp -Force }
        Write-Host "Downloading $($pack.Name)..."
        try {
            Invoke-WebRequest -Uri $pack.Url -OutFile $downloadTemp
            Test-ArchiveStructure -ArchivePath $downloadTemp
            $downloadHash = (Get-FileHash -LiteralPath $downloadTemp -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($expected -and $downloadHash -ne $expected) { throw "Downloaded archive SHA-256 does not match the caller-supplied pin." }
            Move-Item -LiteralPath $downloadTemp -Destination $zip -Force
        } catch {
            if (Test-Path -LiteralPath $downloadTemp) { Remove-Item -LiteralPath $downloadTemp -Force }
            throw "Download or archive validation failed for '$($pack.Name)': $($_.Exception.Message)"
        }
    }
    $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()

    $destination = Join-Path $PacksRoot $pack.Id
    $stampPath = Join-Path $destination ".makeskin-extraction.json"
    $reuseExtracted = $false
    if (Test-Path -LiteralPath $stampPath -PathType Leaf) {
        try {
            $stamp = Get-Content -LiteralPath $stampPath -Raw | ConvertFrom-Json
            $existingFiles = @(Get-ChildItem -LiteralPath $destination -File -Recurse)
            $reuseExtracted = ($stamp.archiveSha256 -eq $hash -and $existingFiles.Count -gt 1)
        } catch { $reuseExtracted = $false }
    }

    if (-not $reuseExtracted) {
        $stage = Join-Path $PacksRoot (".staging-" + $pack.Id + "-" + [Guid]::NewGuid().ToString("N"))
        $backup = Join-Path $PacksRoot (".backup-" + $pack.Id + "-" + [Guid]::NewGuid().ToString("N"))
        New-Item -ItemType Directory -Force -Path $stage | Out-Null
        try {
            Write-Host "Safely extracting $($pack.Name) into a staging directory..."
            Expand-SafeArchive -ArchivePath $zip -DestinationPath $stage
            $stageFiles = @(Get-ChildItem -LiteralPath $stage -File -Recurse)
            if ($stageFiles.Count -eq 0) { throw "Archive extraction produced no files." }
            [pscustomobject]@{ archiveSha256=$hash; extractedFileCount=$stageFiles.Count; extractedUtc=[DateTime]::UtcNow.ToString("o") } |
                ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage ".makeskin-extraction.json") -Encoding UTF8

            if (Test-Path -LiteralPath $destination) {
                Move-Item -LiteralPath $destination -Destination $backup
            }
            try {
                Move-Item -LiteralPath $stage -Destination $destination
                if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Recurse -Force }
            } catch {
                if ((Test-Path -LiteralPath $backup) -and -not (Test-Path -LiteralPath $destination)) {
                    Move-Item -LiteralPath $backup -Destination $destination
                }
                throw
            }
        } catch {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
            throw "Safe extraction failed for '$($pack.Name)': $($_.Exception.Message)"
        }
    } else {
        Write-Host "Reusing verified extraction: $destination"
    }

    $files = @(Get-ChildItem -LiteralPath $destination -File -Recurse | Where-Object { $_.Name -ne ".makeskin-extraction.json" })
    $proxyFiles = @($files | Where-Object { $_.Extension -in @(".proxy", ".mhclo") })
    $materialFiles = @($files | Where-Object { $_.Extension -eq ".mhmat" })
    $imageFiles = @($files | Where-Object { $_.Extension -in @(".png", ".jpg", ".jpeg", ".tif", ".tiff") })
    $packResults += [pscustomobject]@{
        id=$pack.Id; name=$pack.Name; url=$pack.Url; license=$pack.License
        archive=$pack.File; archiveSha256=$hash
        integrityMode=if ($expected) { "caller-pinned-sha256" } else { "https-and-recorded-sha256" }
        extractedDirectory=("packs/" + $pack.Id)
        fileCount=$files.Count; proxyCount=$proxyFiles.Count
        materialCount=$materialFiles.Count; imageCount=$imageFiles.Count
    }
    Write-Host ("  files={0}, proxies={1}, materials={2}, images={3}" -f $files.Count, $proxyFiles.Count, $materialFiles.Count, $imageFiles.Count)
}

$licensePath = Join-Path $InstallRoot "CC0-LICENSE.txt"
$licenseTemp = $licensePath + ".download"
$licenseUrl = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/LICENSE.ASSETS.md"
try {
    Invoke-WebRequest -Uri $licenseUrl -OutFile $licenseTemp
    if ((Get-Item -LiteralPath $licenseTemp).Length -eq 0) { throw "Downloaded license file is empty." }
    Move-Item -LiteralPath $licenseTemp -Destination $licensePath -Force
} catch {
    if (Test-Path -LiteralPath $licenseTemp) { Remove-Item -LiteralPath $licenseTemp -Force }
    throw "Could not download the MakeHuman asset license: $($_.Exception.Message)"
}

$manifest = [pscustomobject]@{
    manifestVersion=1; generatedUtc=[DateTime]::UtcNow.ToString("o")
    provider="MakeHuman Community"; assetLicense="CC0-1.0"
    licenseFile="CC0-LICENSE.txt"; packs=$packResults
}
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $InstallRoot "download-manifest.json") -Encoding UTF8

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
foreach ($packRoot in (Get-ChildItem -LiteralPath $PacksRoot -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -notlike ".staging-*" -and $_.Name -notlike ".backup-*" })) {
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

    $proxyFiles = @(Get-ChildItem -LiteralPath $packRoot.FullName -File -Filter "*.proxy" -Recurse)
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
