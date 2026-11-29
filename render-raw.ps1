param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$File,
    [Parameter(Mandatory = $true, Position = 1)]
    [ValidateSet('portra800', 'k64', 'gold200')]
    [string]$Stock,
    [ValidateRange(-12, 12)]
    [double]$Exposure = 0,
    [ValidateRange(-12, 12)]
    [double]$FilmExposure = 0,
    [ValidateRange(-12, 12)]
    [double]$ReadoutExposure = 0,
    [ValidateRange(128, 1024)]
    [int]$Size = 1024,
    [ValidateSet('stock', 'off')]
    [string]$Finish = 'stock',
    [string]$Output
)

$ErrorActionPreference = 'Stop'
$python = Join-Path $PSScriptRoot 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
if (-not (Test-Path -LiteralPath $python -PathType Leaf)) {
    throw 'Research Python is missing. See docs/scene-to-film/render-raw.md.'
}
$arguments = @(
    (Join-Path $PSScriptRoot 'tools/render_raw.py'), $File,
    '--stock', $Stock,
    '--exposure', $Exposure.ToString([System.Globalization.CultureInfo]::InvariantCulture),
    '--film-exposure', $FilmExposure.ToString([System.Globalization.CultureInfo]::InvariantCulture),
    '--readout-exposure', $ReadoutExposure.ToString([System.Globalization.CultureInfo]::InvariantCulture),
    '--size', $Size.ToString([System.Globalization.CultureInfo]::InvariantCulture),
    '--finish', $Finish
)
if ($Output) {
    $arguments += @('--output', $Output)
}
& $python @arguments
if ($LASTEXITCODE -ne 0) {
    throw "RAW rendering failed (exit $LASTEXITCODE). See the error above."
}
