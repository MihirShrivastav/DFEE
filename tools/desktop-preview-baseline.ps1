param(
    [Parameter(Mandatory = $true)][string]$Output,
    [Parameter(Mandatory = $true)][string]$InputPhoto,
    [string]$SecondPhoto = 'E:/new_raws/7033866904.arw',
    [string]$Script = 'desktop/tests/ui/performance_baseline.script',
    [switch]$ParallelScanBalance
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out = [IO.Path]::GetFullPath((Join-Path $root $Output))
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:TEMP = $out
$env:TMP = $out
$env:DFEE_PREVIEW_TIMINGS = '1'
if ($ParallelScanBalance) { $env:DFEE_RESEARCH_PARALLEL_SCAN_BALANCE = '1' }
else { Remove-Item Env:DFEE_RESEARCH_PARALLEL_SCAN_BALANCE -ErrorAction SilentlyContinue }
& (Join-Path $root 'desktop/tests/run_ui.ps1') -Script (Join-Path $root $Script) -SampleA $InputPhoto -SampleB $SecondPhoto -SampleTiff (Join-Path $out 'unused.tif') -Ui v2 -TimeoutSec 180
$result = $LASTEXITCODE
$log = Get-ChildItem (Join-Path $env:LOCALAPPDATA 'Film Lab/Film Lab/Logs') | Sort-Object LastWriteTime | Select-Object -Last 1
if ($log) { Copy-Item -LiteralPath $log.FullName -Destination (Join-Path $out 'desktop.log') }
exit $result
