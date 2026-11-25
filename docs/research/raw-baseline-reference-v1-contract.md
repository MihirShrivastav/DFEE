# Controlled RAW Baseline V1

Status: BASE-01A implemented and evaluated. Accept offline reference; hold the
photographic default / production integration. [Findings](raw-baseline-reference-v1-findings.md).
Offline only. No film or app changes.
Approved review: [scene-referred foundation](2026-11-25-scene-referred-baseline-review.md).

## Input And Dependency

Reuse the full-size `dfee_halation_reference_input` adapter unchanged at its CLI
boundary. Its `dfee.halation-reference-input.v1` JSON gains the additive
`technical_full_resolution` object: linear ProPhoto/D50 min/max, mean RGB,
negative/above-one channel counts and explicit technical exposure (zero).
The existing camera float proxy, ceiling coverage, camera matrix, exact file
round-trip checks and technical RAW context remain available to HAL-03 consumers.

These are processed/demosaiced integer camera samples, not original spectra or
unrestricted sensor radiance. Processing ceiling coverage is not sensor clipping;
the earlier CFA near-ceiling plateau audit remains independent evidence. Signed
colorimetric coordinates are not nonnegative photon/film-band energies.

`tools/install_baseline_reference.py` installs only the Windows x64 CPython 3.13
wheel for OpenColorIO 2.6.0, with SHA-256
`9f389e858b7cb075a4fa6a0ab893b2cecd0267ac582d6d9992c755d69209a80c`.
It checks official PyPI metadata and downloaded bytes, installs without dependencies
or caches, and records provenance. Shared target:
`cpp_engine/out/build/windows-msvc-vcpkg/research-python/ocio-2.6.0`.
Installed budget 32 MiB; keep at least 5 GiB free. No global Python, new venv,
native OCIO linkage, shipping license payload or duplicated dependency environment.
OpenColorIO's BSD license remains with the research wheel. No external LUT pack.

## Viewing Boundary

Pin built-in config `cg-config-v4.0.0_aces-v2.0_ocio-v2.5`, input
`ACES2065-1`, display `sRGB - Display`, view
`ACES 2.0 - SDR 100 nits (Rec.709)`. Verify all names and no selected creative look.
Use no OCIO environment config or floating latest alias. Record config hash/cache
identity and CPU processor identity. The source reference is the
[official OCIO config/API documentation](https://opencolorio.readthedocs.io/en/latest/api/config.html).

Camera -> linear ProPhoto/D50 uses the adapter's exact matrix. ProPhoto -> XYZ
uses the native developer's PCS coefficients. Bradford-adapt its adopted white
(the PCS matrix applied to equal RGB) to the ACES AP0 adopted white, then convert
XYZ to AP0. This is a relative colorimetric adaptation, not a measured illuminant
spectrum or film conversion. Preserve signed values through this boundary.

Scene EV multiplies stored technical samples; view-only EV multiplies a separate
view input. Both default zero, finite [-16,16]. No auto placement, Lightroom exposure
table, tone/look tables, film curves, spectral recovery, reconstruction or whitening.
OCIO returns encoded display RGB: quantize once, with no second sRGB transfer.
The legacy diagnostic comparison instead clips technical linear sRGB and encodes
sRGB once. Neither displayed image is fed back to the source/material domain.
ACES tone/color-volume handling may change a highlight's displayed chroma; that
is not reconstruction or evidence that its clipped source color was recovered.
At view-control limits, comparison offsets outside [-16,16] are reported as
omitted, not silently clamped. The selected view itself is always evaluated.

Colorimetric matrix source: [ACES2065-1/AP0 specification](https://docs.acescentral.com/encodings/aces2065-1/).
The exact native PCS coefficients and resulting adopted white are recorded in
every case; Bradford adaptation is explicit, not an extra hidden D65 adaptation.

## Execution And Output

```powershell
python tools/install_baseline_reference.py
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_reference_input
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/base01-reference --limit-mib 192 -- python tools/raw_baseline_reference.py --corpus baseline_smoke_v1 --output test-outputs/base01-reference
python tools/research_storage.py run --output test-outputs/base01-tests --limit-mib 4 -- python tests/test_raw_baseline_reference.py --output test-outputs/base01-tests
python tools/research_storage.py status
```

All output directories must be new. A single RAW uses `--raw PATH` instead of
`--corpus`; `--scene-ev`, `--view-ev` default zero and `--long-edge` defaults 1536.
Default reference comparisons use view offsets -2/0/+2 EV, equally scaled 768px
overviews and selected crops retaining proxy pixels. The named corpus uses the
existing night RAF, Canon portrait CR2, reflective-car NEF and lighthouse NEF in
`E:/new_raws`, then a 2048px night convergence check. No source photo copies.

Reports use `dfee.raw-baseline-reference.v1`, including source/profile provenance,
all matrices, exposure, stage statistics, reliability warnings, comparisons,
sampling measurements, timings and a review decision distinct from numerical
execution status. Failure reports remain failed/incomplete, never accepted outputs.
No HTTP/native shipping API or saved-edit schema changes.

Use the existing guarded runner with a 192 MiB session budget, 1 GiB aggregate
research limit and 5 GiB free reserve. Process sequentially; keep only the night
proxies until convergence is checked, then prune exact owned regenerable inputs
with a retention manifest. Retain JSON and reviewed comparisons. Document pruning;
do not silently claim removed proxies remain available. Timings are informative,
not a fixed runtime gate on the user's occupied laptop.
