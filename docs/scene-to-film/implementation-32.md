# Implementation 32: Offline Readout Acutance

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Scope: implement the approved [acutance experiment](kodachrome64-acutance-review-01.md),
not native/app promotion or a change to K64 v2 color/tone.

## Contract And Reuse

`tools/readout_acutance_reference.py` compares exact off, Gaussian unsharp masking
and OpenCV's guided-filter base/detail enhancement. It uses the existing camera
decode, local K64 character and pinned ACES display processor unchanged. Active
arms decode the already encoded display output once and encode once afterwards;
off returns the original encoded values exactly, including qualified OCIO
roundoff. Added grain is not filtered.

Filtering uses cube-root linear sRGB luminance, not film density or Oklab.
Residuals use a shared soft threshold and smooth shadow restraint. Recomposition
uses one scalar linear-RGB gain, bounded by the brightest channel's available
display headroom, rather than per-channel clipping or recoloring. Signed/HDR
scene input is rejected at this bounded readout-only adapter. The source scene
remains immutable. These are authored controls, not measured noise or K64 MTF.

The [frozen study](kodachrome64-acutance-study-v1.json) records the domain, arms
and gates. K64 `authored:kodachrome64-character.v2`, character02 recipe, palette,
tone and explicit early film exposure remain fixed. The balanced curve from
Implementation 31 is not promoted.

Existing-library sources and decisions:

- [Guided filter paper/project](https://people.csail.mit.edu/kaiming/eccv10/index.html):
  use the maintained implementation, not a new edge-aware solver.
- [OpenCV 4.13 filtering API](https://docs.opencv.org/4.13.0/da/d17/group__ximgproc__filters.html):
  `guidedFilter`, full-resolution filtering (`scale=1`), scalar self-guidance.
- [Wheel installation guidance](https://pypi.org/project/opencv-contrib-python-headless/):
  cv2 variants share one namespace; a minimal isolated worker avoids replacing
  the working research/native distributions.

`tools/install_acutance_reference.py` installs only NumPy 2.4.6 and
opencv-contrib-python-headless 4.13.0.92 into one reusable
`research-python/acutance-reference-venv` under the active build. PyPI metadata
and downloaded wheel hashes must both match the committed lock. Runtime checks
interpreter prefix, distribution versions, import locations and guidedFilter.
No global Python, shared film environment or shipping dependency changes.
Installed size: 183,316,312 bytes, within a separate 256 MiB dependency budget;
wheel downloads are removed. Array transport is a bounded float32 pipe protocol.

Installed cv2 notices were inspected: wrapper MIT, OpenCV binary Apache-2.0,
and separately licensed bundled components, including LGPL notices. This is not
a native/shipping license-clearance decision. Keep notices and re-audit actual
linked components before any shipping dependency change.

## Numerical And Photographic Findings

Synthetic cases include constant black/gray/white, strong and weak steps,
antialiased slanted edges, impulses, ramps, known noise, deliberately blurred
edges and five authored sinusoidal periods. Reports retain center profiles,
gradient reversal counts, overshoot, affected columns, noise amplification,
chromaticity, bounds and halo-tile error. These characterize the digital chain,
not emulsion MTF or focus recovery.

The initial threshold 0.002 passed the first fixtures but failed the added weak
step: guided overshoot was 8.08% of a 0.02-linear-Y step. No RAWs launched on
that failed gate. A six-control synthetic sweep is retained rather than hiding
this failure. Threshold 0.004 still overshot 4.65%; 0.006 overshot 1.22%; 0.008
removed the weak-step overshoot but fell below the predeclared useful-detail
gain target. The intermediate 0.007 is tested without changing acceptance gates
or fitting controls to individual photographs.

All six coarse sweep controls failed at least one unchanged gate. The separate
intermediate 0.007 control passes all 96 checks. Measured guided results:

| Fixture | Result |
| --- | --- |
| Strong/weak/slanted step | No changed samples at this control; zero overshoot |
| Blurred step | No changed samples |
| Gray/shadow known noise | Standard-deviation ratios 1.00015 / 1.00372 |
| 4 / 8 pixel sinusoid | Interior amplitude ratios 1.08427 / 1.04017 |
| 16 / 32 / 64 pixel sinusoid | Interior amplitude ratio 1.0 |
| Guided halo tiles | Zero maximum linear-channel difference, 4-pixel halo |

The earlier minimal synthetic-only session is not the complete gate set and
does not overrule the failed weak-edge attempt. Original failed reports remain.
The adapter's convenience default was subsequently aligned to 0.007; the photo
run already supplied that exact value explicitly. No photographic coefficients
changed after inspection; the report preserves its original producer hashes.

Four RAWs rendered sequentially with unchanged technical input identity,
full-resolution statistics, geometry, v2 recipe/profile and trace replay. The
retained report is `test-outputs/k64-acutance-photos-v2-20261129/report.json`, SHA256
`76e50bcfdf0fdba6c41e65f6cc05299cdff11eb2f8f4fa523aa936a9615ac391`.
This document supplies the human visual review after the machine report's
`visual_review: pending` entries; it does not rewrite producer evidence.

All twelve overview/crop PNGs were opened and inspected:

| Case / native locations | Review |
| --- | --- |
| Studio portrait: hair, under-eye/skin | Modest strand definition; no conspicuous new pore or broad face-edge penalty. Difference is restrained, not recovered detail. |
| Sunlit portrait: hair, nose/glasses/skin | Fine texture remains natural at this setting. The glasses/skin boundary does not show the stronger Gaussian edge effect. Cloth is visible only in the overview, so native fabric qualification remains open. |
| Van/foliage: leaves, blue paint | Small leaf/paint texture gain without obvious broad outlines. The paint crop also shows source surface speckle; do not mistake it for added grain or claim measured noise immunity. |
| Night: dark sky, lamp rim | No conspicuous sky-noise or extra lamp-outline penalty on this inspection. Existing lamp/camera highlight rendering is unchanged. Dark-sky maximum channel change is still nonzero (0.00165), so this is not a claim of noise-free processing. |

Native crops are 384 pixels; overview long edge is 768. This first photo
comparison is explicitly output-grid readout processing, not source-scale
spread or preview/export parity. Guided filtering is not guaranteed to
distinguish noise, pores or bokeh from useful detail. Neither portrait contains
qualifying native defocused/bokeh or fabric evidence; those remain open.

## Sampling And Cost

`tools/acutance_sampling_reference.py` separately checks a 512-square authored
ProPhoto scene through the same ACES view. Source origin is (0,0), radius 2
source pixels (2/512 frame fraction); four overlap tiles use a 4-pixel halo.
Their interiors match full-frame filtering exactly. This fixture is not a K64
character render or full-RAW source-scale qualification.

The 384 and 256 reductions explicitly compare source-viewed linear-display AREA
reduction against scene AREA reduction followed by viewing. Off-view-order
maximum channel differences are 0.001090 / 0.001088. Filter-effect disagreement
is 0.003212 / 0.003033, with RMS 0.000334 / 0.000401. Even explicitly rounded
proxy radii do not establish parity. Sampling comparison PNGs and complete
measurements are retained in `k64-acutance-sampling-20261129`.

`tools/acutance_cost_reference.py` measures one 1024-square authored linear-display
fixture, three repetitions, one OpenCV thread, separate processes. Median
off/Gaussian/guided time is 0.00482 / 0.18932 / 0.20386 seconds. Guided process
peak working set is 194,281,472 bytes, up 122,380,288 from the process peak before
filtering. Peak working set includes allocator/import history; it is not an
exact filter allocation measurement. Timings exclude pipes, RAW decode and ACES,
and co-running laptop work makes this a rough cost check, not a speed gate.

The final complete research regression run passes 470 tests, with zero failures,
errors or skips (111.83 seconds), including the new sampling/default-control
tests. The preceding run passes 466 tests. All fourteen existing native suites
pass (44.63 seconds). The expected missing-PFM and intentional storage-limit
negative tests emit warnings; they are not failed suites. The optional plotting
package warning does not skip these numerical/image checks.

## Storage And Reproduction

`tools/archive_research_atlases.py` losslessly gzip-archived five explicitly
selected, completed guard-owned top-level color atlases; byte round trips and
original/archive hashes are recorded in `acutance-retention-20261129/report.json`.
Reclaimed 23,405,413 bytes. Historical evidence is retained; specifically
`curve01-five-raw-20261127-r2`, `curve01-shadow-v2-20261127`,
`portra800-color-v3-20261127`, `portra800-v3-brackets-20261127`, and
`portra800-v3-controls-20261127`. Their `color-atlas.json` files are now
`color-atlas.json.gz`, with identical recoverable JSON bytes. Photos and visual
references remain untouched. The ownership allowlist was not broadened.

From the repository root, using fresh output paths:

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py run --output test-outputs/acutance-install-next --limit-mib 1 -- $py tools/install_acutance_reference.py --output test-outputs/acutance-install-next
python tools/research_storage.py run --output test-outputs/acutance-synthetic-next --limit-mib 2 -- $py tools/kodachrome64_acutance_reference.py --output test-outputs/acutance-synthetic-next
python tools/research_storage.py run --output test-outputs/acutance-photos-next --limit-mib 32 -- $py tools/kodachrome64_acutance_reference.py --output test-outputs/acutance-photos-next --photos
python tools/research_storage.py run --output test-outputs/acutance-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/acutance-tests-next --group research
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

The 32 MiB reservation requires actual aggregate headroom, not increasing the
1 GiB ceiling. Reports and selected comparisons remain; float proxies are
hash-recorded and pruned after validation. No server or endpoint is added.

Completed photo guard: exit zero, 32 MiB limit, 19,151,889-byte sampled peak.
All 24 float proxies (47,190,856 bytes) were hash-recorded and pruned; technical
reports are byte-verified gzip archives. The session retains 13,781,316 bytes,
including 12 photo comparisons, the synthetic atlas, reports and guard record.
No source collection, visual reference or active build was deleted or copied.
Final aggregate scan: 1003.95 MiB / 1024 MiB, D: free 18.19 GiB. No C: spill.
The reproducibility commands above therefore require reviewed headroom before
another 32 MiB batch. Final test evidence is in
`test-outputs/k64-acutance-final-tests-20261129/report.json`.

Additional commands (fresh output paths, same interpreter):

```powershell
python tools/research_storage.py run --output test-outputs/acutance-probe-next --limit-mib 1 -- $py tools/kodachrome64_acutance_reference.py --output test-outputs/acutance-probe-next --probe
python tools/research_storage.py run --output test-outputs/acutance-sampling-next --limit-mib 2 -- $py tools/acutance_sampling_reference.py --output test-outputs/acutance-sampling-next
python tools/research_storage.py run --output test-outputs/acutance-cost-next --limit-mib 1 -- $py tools/acutance_cost_reference.py --output test-outputs/acutance-cost-next
```

## Next Gate

**Accept the guided arm as a restrained offline candidate; hold app/default and
full-RAW source-scale promotion.** The local benefit is small but useful enough
to continue, with fewer obvious high-contrast edge penalties than Gaussian USM.
This is authored readout acutance, not a calibrated K64 sharpness claim.

Next: qualify a source-origin/halo-aware photographic assembly and its reduced
previews, keeping the source-first bypass separate from the existing
scene-reduced baseline. Add native cloth and deliberately defocused edges to
the holdout review. The authored tile result above is a useful prerequisite,
not completion of full-camera/native/app parity. Do not increase sharpening to
compensate for unresolved sampling or tone/color deficiencies. Stock calibration,
broader skin/color-family evidence, illumination and RX10 V characterization
remain open. Grain, bloom, halation, saved edits and installer behavior do not
change in this milestone.
