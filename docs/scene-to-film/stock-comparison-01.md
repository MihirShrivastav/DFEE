# Portra 800 And Kodachrome 64: Matched Comparison

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Scope: compare the current frozen authored tone/color profiles, not recalibrate
either stock or change the application.

## Controls

Left: Portra 800 (`finished-tone01`), verified against its accepted retained
native profile. Right: K64 v2 (`kodachrome64-character02`), verified against the
retained full profile and current versioned native palette controls. No balanced
curve substitution or per-photo stock tweaking.

Each pair shares one full technical RAW decode, inverse-ColorMatrix camera
characterization, highlight policy, early input exposure, coordinates and pinned
ACES view. Readout/view EV are zero. No histogram matching or brightness fitting.
Grain, halation, bloom and acutance are off on both sides: this isolates the
stock tone/color differences rather than compare unequal spatial assemblies.

`tools/stock_pair_reference.py` produces 640-long-edge overview pairs and one
192-pixel native crop pair per case. Both arms must match source/exposed samples,
profiles, placement and geometry. Traced outputs must match actual float pixels;
viewing must not mutate the scene. No second display encoding is applied.

## Visual Review

All eight comparisons were opened and inspected. These observations describe
our current authored profiles, not measured historical film fidelity.

| Case / shared input placement | Observed difference |
| --- | --- |
| Portrait / +1 EV | K64 has stronger facial contrast, warmer skin/hair and richer lips. Portra is softer and more restrained. Native skin texture remains present in both. |
| Flower / +2 EV | Portra water/sky is distinctly more cyan and colorful; K64 blues are more subdued, with stronger warm petals and a different foliage palette. This shows why the profiles should not be ranked by one saturation slider. |
| Red car / +2 EV | K64 red paint is deeper and punchier; Portra is lighter and more coral. Chrome remains distinct in both, with no newly added glow. |
| Night / +1 EV | K64 signs and warm lights have more color/tonal weight and deeper surrounding shadows. Portra is gentler. The source lamp glow and uncertain clipped core are not a newly simulated film halation result. |

Evidence directory: `test-outputs/portra800-k64-pairs-final-20261129`.
Open `portrait-overview.png`, `flower-overview.png`, `reflective-overview.png`
and `night-overview.png`; corresponding `*-crop0.png` files are native crops.
The producer report's pending visual-review entries are supplemented by this
subsequent inspection record, not rewritten as automatic visual passes.

## Validation And Retention

Four focused comparison-tool tests pass: matched controls, mismatched
profile/exposure/source rejection, missing arms/traces and pre-decode case
validation. No shared renderer implementation changed, and no full-suite rerun
is claimed for this diagnostic-only addition.

The initial wrapper attempt failed because the K64 sample API emits a compact
parameter object while actual RAW records additionally carry hue-kernel and
evidence metadata. Numeric parameters and pixels were not the issue. The wrapper
now compares the full retained profile, independently checked against current
native controls; it does not discard arbitrary mismatching fields. That failed
attempt is not a passing render. Its regenerable proxies were hash-recorded and
pruned and its native report archived losslessly. The retention record is
`test-outputs/stock-pair-failed-retention-20261129/report.json`.

Final photo guard completed, exit zero: 16 MiB session limit, 11,546,794-byte
sampled peak. All 24 float proxies (32,345,032 bytes) were hash-recorded and
pruned; native reports are byte-verified gzip archives. Approximately 4.25 MiB
remain, including eight comparisons and provenance. No source photos, references,
profiles, defaults or active builds were changed or duplicated.

After review, only the narrow crop headers were shortened to fit. Each PNG's
image body was checked byte-for-byte unchanged; original/new PNG hashes are in
`test-outputs/stock-pair-label-review-20261129/report.json`. The runner now uses
the same short crop labels. This does not change any rendered pixels or settings.

Aggregate after comparison: 1008.24 MiB / 1024 MiB, D: free 18.17 GiB. Another
16 MiB reservation requires reviewed headroom; no C: spill or higher storage cap.

## Reproduce

From the repository root, with a fresh output path and sufficient headroom:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py run --output test-outputs/stock-pairs-next --limit-mib 16 -- $py tools/stock_pair_reference.py --output test-outputs/stock-pairs-next
# Optional smaller selection:
python tools/research_storage.py run --output test-outputs/stock-pair-portrait-next --limit-mib 10 -- $py tools/stock_pair_reference.py --output test-outputs/stock-pair-portrait-next --cases portrait
& $py -m unittest discover -s tests -p test_stock_pair_reference.py
python tools/research_storage.py status
```

This is an offline comparison command, not an endpoint or app migration.
The comparison alone does not justify retuning either profile. Full-source
spatial assembly/preview parity remains the previously recorded next gate.
