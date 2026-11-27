# Spatial Findings 22

Date: 2026-11-27. Scope: [Implementation 22](implementation-22.md), offline only.

## Decision

**Accept the isolated stage and conservative offline candidate for combined-look
review. Hold stock defaults, strong/CineStill-specific settings and app promotion.**
The accepted tone/color profile and sole ACES viewing transform are unchanged.
Grain was off; its independent readout adapter is unchanged. This tests practical
appearance building blocks, not measured film chemistry. Luminance-only return
lacks source spectral selectivity, limiting strong effects and stock matching.

## Actual Photographs

Fixed authored settings: bloom fraction .04, sigma .25 mm; halation gain .012,
sigma .10 mm; return ProPhoto coordinates [1,.08,.015], normalized to unit Y.
Virtual gate 36x24 mm, oriented to the complete frame, not camera sensor geometry.
Input placement remains night/portrait +1 EV, car/flower +2 EV. Nonzero effects
apply that gain before transport and receive character EV 0; readout EV is zero.

| Subject | Inspection | Observations / limits |
| --- | --- | --- |
| Night lamp/signals/signs | Overview and 384x384 native lamp-boundary crop | Soft bloom, small continuous warm fringe; no obvious purple wash, detached outline, dark rim or sign-wide red cloud at this gain. Existing lamp flare is already in the RAW. NOT a demonstrated distinctive CineStill red fringe. |
| Portrait | Overview and native earring/skin crop | Detail remains visible; gentle bloom. Halation adds some overall warmth to skin/background; this uniform contribution is measured, not secretly balanced away. Strong gains and broader skin/light coverage remain open. |
| Reflective red car | Overview and native chrome/red-paint crop | Local chrome scatter, retained contrast; no obvious broad paint-triggered red haze at this gain. Not proof that stronger controls are harmless on saturated surfaces. |
| Flower/sea/foliage | Overview and native petal crop | Color/contrast remain; mild softening, some warm/cool-color displacement after viewing. Larger halation delta than portrait; the source approximation is not color-neutral. |

All ten retained comparison PNGs were opened: overview/crop for four subjects,
plus the wider night overview/crop. Off/bloom above; halation/both below. No exposure
matching, whitening, rebaselining, stock retuning or grain concealed the result.
The first tight night crop was mostly clipped core and insufficient for fringe
review; the wider native boundary pass addresses that review gap.

Encoded-display RMS difference from off, 0..1 units, not perceptual Delta E:

| Subject | Bloom | Halation | Both |
| --- | --- | --- | --- |
| Night, 448px overview | .004302 | .005177 | .007599 |
| Portrait, 448px overview | .001632 | .005666 | .005994 |
| Reflective car, 448px overview | .005404 | .009033 | .012012 |
| Flower, 384px overview | .003172 | .021258 | .021882 |

These are within-case ablations, not resolution-independent cross-image stock
rankings. Part of the halation delta is uniform warmth, not an isolated fringe.

Night pre-film maximum-Y source is [2795,2189], near the red signal, NOT the
visually white street lamp. Its source Y is 3.87262845 and returned Y there is
.02214581, confirming the largest scalar source is not vetoed. This is not the
lamp's lost brightness: clipped exposure remains unknown. The lamp-boundary crop
is separate visual evidence, not proof of recovered brightness or spectra.

## Numerical And Contract Checks

- All 13 native CTest suites pass, final observed runtime 39.64 s.
- All 384 research Python tests pass, zero failures/errors/skips, 98.63 s.
- Nine new reference tests cover off/black, signed/HDR, exposure scaling,
  nonnegative-source superposition, equal-Y behavior, uniform interior, impulse/
  edge localization, area growth, integrated AREA reduction, negative-Y exclusion
  and malformed/underresolved/resource-bound inputs.
- Independent float64 Python/native float32 impulse maximum error: 1.5523e-7.
- Fresh pixel instances/revisions reject stale analysis; capture/highlight evidence
  stays intact. Repeated spatial application is rejected.
- Every retained batch's full profile matches the prior accepted tone/color profile
  exactly. Final qualification also verifies the prior controls hash/profile,
  not just agreement with the rebuilt worker's own standard profile.

Impulse reduced-transport discrepancy is .156619 relative L1 despite conserved
integrated AREA contribution. This pins a known sampling difference, NOT a 15.7%
preview acceptance tolerance. Transport operates on the full frame before AREA/
ROI. Nonlinear character/view/grain versus resizing remains a separate parity
gate. Finite-aperture edges depend on the declared zero-exterior boundary.

## Evidence And Retention

- `test-outputs/scene-spatial-20261127`: initial guard-stopped attempt; no accepted
  photos. Regenerable atlas/PFMs pruned with hashes/bytes in
  `pruned-intermediates.json`; master says interrupted, not complete.
- `test-outputs/scene-spatial-final-20261127`: validated night/portrait/reflective
  cases, six PNGs. Master stopped at flower and is explicitly interrupted.
  Completed cases remain valid. Unfinished flower PFMs removed with manifest
  `pruned-interrupted-flower.json`.
- `test-outputs/scene-spatial-flower-20261127`: complete flower/two PNGs;
  12 MiB cap, observed peak 7.82 MiB.
- `test-outputs/scene-spatial-boundary-20261127`: complete wider night/two PNGs;
  14 MiB cap, observed peak 11.93 MiB.
- `test-outputs/scene-spatial-qualification-20261127`: complete final rebuilt
  worker, independent reference and prior full-profile verification.
- `test-outputs/scene-spatial-regressions-20261127`: complete research regression
  report; 8 MiB cap, observed peak 1 MiB.

First three subjects used the initial worker. Later changes add peak diagnostics
and configurable retained technical overview size; spatial equations, controls
and frozen character are unchanged. Each batch records its actual producer hash;
do not rewrite old provenance or call a stopped master complete.

No new spatial PFMs remain. Final aggregate **1010.87 MiB /1024 MiB**, D: free
**18.40 GiB**. No source/user photo, reviewed reference or active build deleted;
no C: spill, new environment or duplicate build tree. Only 13.13 MiB headroom
remains; larger reservations require reviewed pruning, not a raised aggregate cap.
Smaller retained overview output does not reduce transport resolution.

Reproduce from repository root; define `$py` as in Implementation 22:

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/spatial-flower-NEW --limit-mib 12 -- $py tools/scene_spatial_reference.py --output test-outputs/spatial-flower-NEW --cases flower --overview-edge 384
# Historical boundary command; requires 14 MiB aggregate headroom before launch.
python tools/research_storage.py run --output test-outputs/spatial-boundary-NEW --limit-mib 14 -- $py tools/scene_spatial_reference.py --output test-outputs/spatial-boundary-NEW --cases night --overview-edge 256 --crop-edge 384 --wide-crop
```

## Next Gate

Review off / existing grain / spatial effects / spatial+grain with shared source
identity/full-frame geometry. Then begin the requested Kodachrome 64 reversal
profile; do not restart the accepted local tone/color tuning loop. Strong halation,
stock-specific spread/color, source spectral selectivity, film-balance behavior,
acutance, camera coverage, nonlinear preview/export parity, optimization and
versioned desktop delivery remain open. Offline success is not app integration.
