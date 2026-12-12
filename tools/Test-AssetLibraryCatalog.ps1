[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$AssetRoot,
    [string]$CatalogPath = "",
    [string]$ReportPath = ""
)

$ErrorActionPreference = "Stop"
$AssetRoot = [IO.Path]::GetFullPath($AssetRoot)
if (-not (Test-Path -LiteralPath $AssetRoot -PathType Container)) {
    throw "Asset root does not exist: $AssetRoot"
}
if (-not $CatalogPath) { $CatalogPath = Join-Path $AssetRoot "asset-library.json" }
if (-not $ReportPath) { $ReportPath = Join-Path $AssetRoot "asset-library-validation.json" }
$CatalogPath = [IO.Path]::GetFullPath($CatalogPath)
$ReportPath = [IO.Path]::GetFullPath($ReportPath)
if (-not (Test-Path -LiteralPath $CatalogPath -PathType Leaf)) {
    throw "Asset catalog does not exist: $CatalogPath"
}

$catalog = Get-Content -LiteralPath $CatalogPath -Raw | ConvertFrom-Json
$allowedCategories = @("Shape", "Skin", "Cloth", "Hair", "鞋子", "配饰")
$allowedPreviewStates = @(
    "source-image", "source-thumbnail", "model-render-pending",
    "rendered_3d", "material_preview", "placeholder", "failed"
)
if ($catalog.schemaVersion -ne 1) {
    throw "Unsupported asset catalog schema version: $($catalog.schemaVersion)"
}
if ($null -eq $catalog.entries) {
    throw "Asset catalog has no entries array."
}
$entries = @($catalog.entries)
if ($catalog.totalAssets -ne $entries.Count) {
    throw "Catalog totalAssets=$($catalog.totalAssets) but entries=$($entries.Count)."
}

$rootPrefix = $AssetRoot.TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
$seenIds = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$categoryCounts = [ordered]@{}
foreach ($category in $allowedCategories) { $categoryCounts[$category] = 0 }
$formatCounts = @{}
$missingFiles = [Collections.Generic.List[string]]::new()
$missingPreviews = [Collections.Generic.List[string]]::new()
$invalidRows = [Collections.Generic.List[string]]::new()

foreach ($entry in $entries) {
    $id = [string]$entry.id
    $relative = [string]$entry.relativePath
    $category = [string]$entry.category
    $format = [string]$entry.format
    $previewState = [string]$entry.previewStatus
    if ([string]::IsNullOrWhiteSpace($id) -or -not $seenIds.Add($id)) {
        $invalidRows.Add("Missing or duplicate asset id: $id")
    }
    if ($category -notin $allowedCategories) {
        $invalidRows.Add("Unknown category '$category' for $relative")
    } else {
        $categoryCounts[$category]++
    }
    if ($previewState -notin $allowedPreviewStates) {
        $invalidRows.Add("Unknown preview state '$previewState' for $relative")
    }
    if ($entry.sha256 -notmatch '^[a-fA-F0-9]{64}$') {
        $invalidRows.Add("Invalid SHA-256 metadata for $relative")
    }
    if ($relative -match '(^/|^[a-zA-Z]:|(^|/)\.\.(/|$)|\\)' -or [string]::IsNullOrWhiteSpace($relative)) {
        $invalidRows.Add("Unsafe or empty relativePath: $relative")
        continue
    }

    try {
        $assetPath = [IO.Path]::GetFullPath([IO.Path]::Combine($AssetRoot, $relative.Replace('/', [IO.Path]::DirectorySeparatorChar)))
    } catch {
        $invalidRows.Add("Cannot resolve asset path '$relative': $($_.Exception.Message)")
        continue
    }
    if (-not $assetPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        $invalidRows.Add("Asset path escapes asset root: $relative")
        continue
    }
    if (-not (Test-Path -LiteralPath $assetPath -PathType Leaf)) {
        $missingFiles.Add($relative)
        continue
    }
    $actualBytes = (Get-Item -LiteralPath $assetPath).Length
    if ([long]$entry.bytes -ne $actualBytes) {
        $invalidRows.Add("Byte-size mismatch for $relative (catalog=$($entry.bytes), actual=$actualBytes)")
    }

    if (-not $formatCounts.ContainsKey($format)) { $formatCounts[$format] = 0 }
    $formatCounts[$format]++

    $thumbnail = [string]$entry.thumbnailPath
    if ($thumbnail) {
        if ($thumbnail -match '(^/|^[a-zA-Z]:|(^|/)\.\.(/|$)|\\)') {
            $invalidRows.Add("Unsafe thumbnail path '$thumbnail' for $relative")
        } else {
            $thumbnailPath = [IO.Path]::GetFullPath([IO.Path]::Combine($AssetRoot, $thumbnail.Replace('/', [IO.Path]::DirectorySeparatorChar)))
            if (-not $thumbnailPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
                $invalidRows.Add("Thumbnail path escapes asset root: $thumbnail")
            } elseif (-not (Test-Path -LiteralPath $thumbnailPath -PathType Leaf)) {
                $missingPreviews.Add("$relative -> $thumbnail")
            }
        }
    } elseif ($previewState -in @("source-image", "source-thumbnail", "rendered_3d", "material_preview")) {
        $missingPreviews.Add("$relative -> preview path missing (state=$previewState)")
    }
}

$missingCount = $missingFiles.Count
$previewMissingCount = $missingPreviews.Count
$invalidCount = $invalidRows.Count
$report = [ordered]@{
    schemaVersion = 1
    generatedUtc = [DateTime]::UtcNow.ToString("o")
    assetRoot = $AssetRoot
    catalogPath = $CatalogPath
    totalAssets = $entries.Count
    categoryCounts = $categoryCounts
    formatCounts = $formatCounts
    missingFiles = @($missingFiles)
    missingPreviews = @($missingPreviews)
    invalidRows = @($invalidRows)
    passed = ($missingCount -eq 0 -and $invalidCount -eq 0)
}
$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $ReportPath -Encoding UTF8

Write-Host "Asset catalog validation: total=$($entries.Count), missingFiles=$missingCount, missingPreviews=$previewMissingCount, invalidRows=$invalidCount"
foreach ($category in $allowedCategories) {
    Write-Host ("  {0}: {1}" -f $category, $categoryCounts[$category])
}
Write-Host "Validation report: $ReportPath"

if ($missingCount -gt 0 -or $invalidCount -gt 0) {
    if ($missingCount -gt 0) { $missingFiles | Select-Object -First 30 | ForEach-Object { Write-Host "MISSING FILE: $_" } }
    if ($invalidCount -gt 0) { $invalidRows | Select-Object -First 30 | ForEach-Object { Write-Host "INVALID: $_" } }
    throw "Asset catalog validation failed. Missing preview files are reported separately and do not fail packaging."
}
