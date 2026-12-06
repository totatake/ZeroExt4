param(
    [string]$Version = "",
    [string]$GuiDir = "$PSScriptRoot\..\build\gui",
    [string]$OutDir = "$PSScriptRoot\..\dist",
    [string]$FlavorSuffix = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path "$PSScriptRoot\..").Path

if ([string]::IsNullOrWhiteSpace($Version)) {
    $cmakeContent = Get-Content (Join-Path $RepoRoot "CMakeLists.txt") -Raw
    if ($cmakeContent -notmatch 'project\(ZeroExt4\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
        throw "Could not parse ZeroExt4 VERSION from CMakeLists.txt; pass -Version explicitly."
    }
    $Version = $matches[1]
}

$TagVer = if ($Version.StartsWith("v")) { $Version } else { "v$Version" }
$ResolvedGuiDir = (Resolve-Path $GuiDir).Path
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$ResolvedOutDir = (Resolve-Path $OutDir).Path

$ZipName = "ZeroExt4-$TagVer-win-x64$FlavorSuffix.zip"
$ZipPath = Join-Path $ResolvedOutDir $ZipName
$ShaPath = "$ZipPath.sha256"

if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
if (Test-Path $ShaPath) { Remove-Item -Force $ShaPath }

# Collect files as (EntryName, SourcePath) pairs, sorted ordinally for byte-level determinism.
$Entries = New-Object 'System.Collections.Generic.List[object]'

Get-ChildItem -Path $ResolvedGuiDir -Recurse -File | ForEach-Object {
    if ($_.Extension -ieq ".pdb") { return }
    if ($_.Name -like "ZeroExt4.Gui.Tests*") { return }
    $rel = $_.FullName.Substring($ResolvedGuiDir.Length).TrimStart('\', '/').Replace('\', '/')
    $Entries.Add([PSCustomObject]@{ Entry = $rel; Source = $_.FullName })
}

$DocsToBundle = @(
    @{ Entry = "LICENSE";                  Source = (Join-Path $RepoRoot "LICENSE") },
    @{ Entry = "THIRD_PARTY_NOTICES.md";   Source = (Join-Path $RepoRoot "THIRD_PARTY_NOTICES.md") },
    @{ Entry = "README.md";                Source = (Join-Path $RepoRoot "README.md") },
    @{ Entry = "README.ja.md";             Source = (Join-Path $RepoRoot "README.ja.md") },
    @{ Entry = "docs/guides/usage.md";     Source = (Join-Path $RepoRoot "docs\guides\usage.md") }
)

foreach ($doc in $DocsToBundle) {
    if (-not (Test-Path $doc.Source)) {
        throw "Required bundled document not found: $($doc.Source)"
    }
    $Entries.Add([PSCustomObject]@{ Entry = $doc.Entry; Source = $doc.Source })
}

$SortedEntries = $Entries | Sort-Object -Property Entry -CaseSensitive

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$FixedTimestamp = [DateTimeOffset]::new(1980, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
$Fs = [System.IO.File]::Open($ZipPath, [System.IO.FileMode]::Create, [System.IO.FileAccess]::ReadWrite)
try {
    $Archive = New-Object System.IO.Compression.ZipArchive($Fs, [System.IO.Compression.ZipArchiveMode]::Create, $false)
    try {
        foreach ($item in $SortedEntries) {
            $zipEntry = $Archive.CreateEntry($item.Entry, [System.IO.Compression.CompressionLevel]::Optimal)
            $zipEntry.LastWriteTime = $FixedTimestamp
            $entryStream = $zipEntry.Open()
            try {
                $inStream = [System.IO.File]::OpenRead($item.Source)
                try {
                    $inStream.CopyTo($entryStream)
                } finally {
                    $inStream.Dispose()
                }
            } finally {
                $entryStream.Dispose()
            }
        }
    } finally {
        $Archive.Dispose()
    }
} finally {
    $Fs.Dispose()
}

$Hash = (Get-FileHash -Path $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
"$Hash  $ZipName" | Set-Content -Path $ShaPath -Encoding ascii

$ZipBytes = (Get-Item $ZipPath).Length
Write-Host ("Packaged {0} ({1} entries, {2:N0} bytes) SHA256={3}" -f $ZipPath, $SortedEntries.Count, $ZipBytes, $Hash)
