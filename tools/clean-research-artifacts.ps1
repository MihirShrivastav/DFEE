[CmdletBinding()]
param(
    [switch]$Apply,
    [switch]$IncludeExternalAudits,
    [string]$Repository = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath $Repository).Path.TrimEnd('\')
if (-not (Test-Path -LiteralPath (Join-Path $repo 'cpp_engine/CMakeLists.txt'))) {
    throw 'Not a DFEE workspace'
}
$buildRoot = Join-Path $repo 'cpp_engine/out/build'
$testRoot = Join-Path $repo 'test-outputs'
$externalRoot = Join-Path $env:LOCALAPPDATA 'DFEE-audits'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$archive = Join-Path $testRoot "_retained/cleanup-$stamp"
$metadataExtensions = @('.json', '.log', '.txt', '.yaml', '.yml', '.ini', '.md')
$actions = [Collections.Generic.List[object]]::new()
$copied = [Collections.Generic.List[object]]::new()
$snapshots = [Collections.Generic.List[object]]::new()

function Assert-ChildPath([string]$Path, [string]$Root) {
    $absolute = [IO.Path]::GetFullPath($Path).TrimEnd('\')
    $base = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    if (-not $absolute.StartsWith($base + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Path escapes intended root: $absolute"
    }
    # Resolve-Path alone does not protect against junctions in ancestor directories.
    $current = $absolute
    while ($current.Length -ge $base.Length) {
        if (Test-Path -LiteralPath $current) {
            if ((Get-Item -LiteralPath $current -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Refusing reparse-point traversal: $current"
            }
        }
        if ($current -eq $base) { break }
        $current = Split-Path -Parent $current
    }
    return $absolute
}

function Get-SafeFiles([string]$Directory) {
    $pending = [Collections.Generic.Stack[string]]::new()
    $pending.Push($Directory)
    while ($pending.Count) {
        foreach ($item in Get-ChildItem -LiteralPath $pending.Pop() -Force) {
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Refusing nested reparse point: $($item.FullName)"
            }
            if ($item.PSIsContainer) { $pending.Push($item.FullName) }
            else { $item }
        }
    }
}

function Add-FileRemoval($File, [string]$Root) {
    $path = Assert-ChildPath $File.FullName $Root
    $actions.Add([PSCustomObject]@{ Path=$path; Bytes=[long]$File.Length; Kind='file'; Root=$Root })
}

function Copy-Metadata($File, [string]$SourceRoot, [string]$Group) {
    $relative = $File.FullName.Substring($SourceRoot.TrimEnd('\').Length).TrimStart('\')
    $destination = Join-Path (Join-Path $archive $Group) $relative
    if ($Apply) {
        New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
        Copy-Item -LiteralPath $File.FullName -Destination $destination
        if ((Get-FileHash -LiteralPath $File.FullName).Hash -ne (Get-FileHash -LiteralPath $destination).Hash) {
            throw "Archive verification failed: $($File.FullName)"
        }
    }
    $copied.Add([PSCustomObject]@{ Source=$File.FullName; RetainedAt=$destination; Bytes=[long]$File.Length })
}

# Preserve originals placed directly in test-outputs, independent of their names.
$protected = @()
if (Test-Path -LiteralPath $testRoot) {
    $protected = @(Get-ChildItem -LiteralPath $testRoot -File | Where-Object {
        $_.Extension.ToLowerInvariant() -in @('.jpg', '.jpeg', '.raf', '.nef', '.cr2', '.cr3', '.arw', '.dng')
    } | ForEach-Object { [PSCustomObject]@{ Path=$_.FullName; Hash=(Get-FileHash -LiteralPath $_.FullName).Hash } })
}

if (Test-Path -LiteralPath $buildRoot) {
    foreach ($directory in Get-ChildItem -LiteralPath $buildRoot -Directory -Force) {
        if ($directory.Name -notmatch '^(tex01|num02|col01b-|grain-user-review-|hal01-golden-audit-|libraw-required-check$)') { continue }
        $path = Assert-ChildPath $directory.FullName $buildRoot
        $files = @(Get-SafeFiles $path)
        foreach ($file in $files) {
            if (($file.Extension.ToLowerInvariant() -in $metadataExtensions -or
                 $file.Name.EndsWith('.json.gz', [StringComparison]::OrdinalIgnoreCase)) -and $file.Length -le 1MB) {
                Copy-Metadata $file $buildRoot 'build-reports'
            }
        }
        $bytes = [long](($files | Measure-Object Length -Sum).Sum)
        $actions.Add([PSCustomObject]@{ Path=$path; Bytes=$bytes; Kind='directory'; Root=$buildRoot })
        $snapshots.Add($directory.Name)
    }
    foreach ($file in Get-ChildItem -LiteralPath $buildRoot -File -Filter '*.pfm') {
        Add-FileRemoval $file $buildRoot
    }
}

if (Test-Path -LiteralPath $testRoot) {
    foreach ($directory in Get-ChildItem -LiteralPath $testRoot -Directory -Force) {
        $marker = Join-Path $directory.FullName '.dfee-research-run.json'
        $ownedRun = $false
        if (Test-Path -LiteralPath $marker) {
            $owner = Get-Content -LiteralPath $marker -Raw | ConvertFrom-Json
            $ownedRun = $owner.schema -eq 'dfee.research-run.v1' -and $owner.output -eq $directory.FullName
        }
        if (-not $ownedRun -and $directory.Name -notmatch '^(800t-|bloom01-|grain-structure-|hal0[23]|tex01[cdf]-)') { continue }
        $path = Assert-ChildPath $directory.FullName $testRoot
        foreach ($file in Get-SafeFiles $path) {
            $extension = $file.Extension.ToLowerInvariant()
            if ($extension -in $metadataExtensions -or
                $file.Name.EndsWith('.json.gz', [StringComparison]::OrdinalIgnoreCase) -or
                ($extension -eq '.csv' -and $file.Length -le 1MB)) { continue }
            $relative = $file.FullName.Substring($path.Length).TrimStart('\')
            $keep = $extension -eq '.png' -and (
                $directory.Name -eq 'hal02c-night-release' -or
                $directory.Name -eq 'hal02d-inspection' -or
                ($directory.Name -in @('hal02d-outward-candidate','hal02d-gain-radius-candidate') -and $relative -eq 'red_extreme.png')
            )
            if (-not $keep) { Add-FileRemoval $file $testRoot }
        }
    }
    foreach ($file in Get-ChildItem -LiteralPath $testRoot -File) {
        if ($file.Name -eq 'hal02a-bloom01-real-raw.tif') { Add-FileRemoval $file $testRoot }
    }
}

$junction = Join-Path $testRoot 'hal03-exposure-night'
$externalNames = @('hal03-exposure-night-failed','hal03-exposure-night-v2','hal03-exposure-night-v3',
    'hal03-exposure-night-inspection','hal03-exposure-portrait','hal03-exposure-portrait-inspection')
if ($IncludeExternalAudits -and (Test-Path -LiteralPath $externalRoot)) {
    foreach ($name in $externalNames) {
        $path = Join-Path $externalRoot $name
        if (-not (Test-Path -LiteralPath $path)) { continue }
        $path = Assert-ChildPath $path $externalRoot
        $files = @(Get-SafeFiles $path)
        foreach ($file in $files) {
            if (($file.Extension -eq '.json' -and $file.Length -le 1MB) -or
                ($name -like '*-inspection' -and $file.Extension -eq '.png')) {
                Copy-Metadata $file $externalRoot 'external-audits'
            }
        }
        $actions.Add([PSCustomObject]@{ Path=$path; Bytes=[long](($files | Measure-Object Length -Sum).Sum);
            Kind='directory'; Root=$externalRoot })
    }
}

$report = [ordered]@{ Schema='dfee.research-cleanup.v1'; Applied=[bool]$Apply; CreatedAt=(Get-Date -Format o);
    Repository=$repo; Removed=$actions; RetainedCopies=$copied; ProtectedOriginals=$protected;
    PlannedBytes=[long](($actions | Measure-Object Bytes -Sum).Sum) }
Write-Output ("Planned reclamation: {0:N2} GiB across {1} targets; {2} compact files retained" -f
    ($report.PlannedBytes/1GB), $actions.Count, $copied.Count)
if (-not $Apply) {
    $actions | Group-Object Root | ForEach-Object {
        [PSCustomObject]@{ Root=$_.Name; GiB=[math]::Round(($_.Group | Measure-Object Bytes -Sum).Sum/1GB,2); Targets=$_.Count }
    }
    Write-Output 'Dry run only. Use -Apply to remove these generated artifacts.'
    return
}

# The one known junction is removed as a link, never recursively traversed.
if ($IncludeExternalAudits -and (Test-Path -LiteralPath $junction)) {
    $link = Get-Item -LiteralPath $junction -Force
    $expected = Join-Path $externalRoot 'hal03-exposure-night-failed'
    if ($link.LinkType -ne 'Junction' -or @($link.Target).Count -ne 1 -or $link.Target[0] -ne $expected) {
        throw 'Unexpected exposure-audit junction target; refusing cleanup'
    }
    [IO.Directory]::Delete($junction)
}
New-Item -ItemType Directory -Path $archive -Force | Out-Null
$manifest = Join-Path $archive 'cleanup-manifest.json'
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifest -Encoding UTF8
foreach ($action in $actions) {
    $path = Assert-ChildPath $action.Path $action.Root
    if ($action.Kind -eq 'directory') {
        # Recheck nested links immediately before recursive deletion.
        $null = @(Get-SafeFiles $path)
        Remove-Item -LiteralPath $path -Recurse -Force
    } else { Remove-Item -LiteralPath $path -Force }
}
foreach ($original in $protected) {
    if ((Get-FileHash -LiteralPath $original.Path).Hash -ne $original.Hash) {
        throw "Protected original changed: $($original.Path)"
    }
}
$report['CompletedAt'] = Get-Date -Format o
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifest -Encoding UTF8
Write-Output "Cleanup complete. Manifest and retained reports: $archive"
