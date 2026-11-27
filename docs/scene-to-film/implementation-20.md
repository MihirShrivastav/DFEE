# Implementation 20: Frozen-Look Holdouts And Exposure Review

Date: 2026-11-27. Branch: `scene-analysis-v2`. Offline research only.

## Decision

**Accept/freeze the current local Portra-inspired look for the next assembly
milestone.** No new tone, hue, saturation, depth, compression or cast coefficients
were needed for this pass. The user's accepted tone foundation remains unchanged.
This closes this bounded local tone/color generalization pass, not the complete
engine, all-stock authoring or shipping integration.

Plain English: we tried the same look on different pictures rather than keep
tuning the flower. Strong colors remain distinct, skin is usable, and changing
film exposure behaves predictably in the inspected examples. We added reusable
validation tooling, not another correction layered onto the photographs.

## Research And Reuse Decision

Rechecked Kodak's [Portra 800 technical data](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4040_portra_800.pdf)
and [product description](https://kodakprofessional.com/photographers/film/color/kodak-professional-portra-800-film/528).
These support balanced color and natural-skin goals, not the authored hue rotations
or tone knots used here. No measured stock-calibration claim is made.

The [ACES chroma-compression documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
and [gamut-compression documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/gamut-compression/)
describe display-rendering responsibilities already owned by the pinned processor.
Reuse that implementation unchanged; do not add another global highlight
desaturation/gamut stage without evidence of a gap. Material-side chroma shaping
and final viewing remain distinct. No custom solver or dependency installation.

## Delivered Tool And Contract

`tools/finished_look_reference.py` reads the versioned
[corpus manifest](finished-look-corpus-v1.json) and existing completed native tone
qualification. It supports arbitrary explicitly declared RAW paths, rather than
modifying old five-case constants or pretending new photos have old baselines.

- Pinned `finished-tone01` profile verified against native controls and authored
  target; native/control/target hashes checked before rendering.
- One full-size technical decode and fresh bound analysis per rendered case;
  existing camera characterization, reconstruction policy and sole ACES view.
- Four controls: no film at the declared placement; frozen film at -1/0/+1 film
  EV. Output/readout and view EV remain zero. No histogram placement or fitting.
- Explicit 640-long-edge overviews and one 192-pixel native-scale crop per case.
  Panels use equal scale within each comparison, with fixed 2x2 ordering:
  no film / film -1 on top; film 0 / film +1 below.
- Actual point/image checks, source immutability, unchanged profiles, source
  samples/coordinates and correct exposure ledgers. Signed/HDR material is not
  PNG-clipped before the view; display clamping is quantified separately.
- `--reuse-completed` references verified completed cases read-only, even when an
  earlier master stopped on a later case. Changed crop/placement triggers a fresh
  render. Changed producer/profile/view or incomplete evidence rejects reuse.
- An unsupported camera is an explicit report entry, with its reason and
  `fallback_used: false`. The master says `complete_with_unsupported`, not an
  unqualified all-input pass. Other numerical/processing errors still fail.

Schemas: input `dfee.finished-look-corpus.v1`, output
`dfee.finished-look-review.v1`. This adds no endpoint, app setting or saved-edit
format. Inventory mode reads embedded camera previews only to select subjects;
those JPEGs never enter the film pipeline or count as film render evidence.

## Photographic Results

Four photos not used in the preceding five-case look-development set were rendered,
plus the portrait anchor. This brings combined appearance coverage to **nine
distinct successfully rendered RAWs**, not nine new holdouts. A sixth case in this
manifest was attempted but remains unsupported.

All five successful overviews and five selected crops were inspected, including
the corrected Fuji petal crop. Findings are authored visual judgments:

| Case / explicit placement | Finding and limit |
| --- | --- |
| Surfboards / +2 EV | Yellow boards, red tips and blue board/sky remain distinct. Nominal is richer than the no-film control; +1 is brighter without collapsing everything to one yellow. Texture crop remains visible. Portrait orientation is correct. |
| Guitarist / +1 EV | Face, hair, instrument and dark clothing separate without a new skin hue boundary or spatial halo. +1 opens skin/shadows; -1 remains deliberately dark. One additional complexion is not broad skin/ethnicity coverage. |
| Purple flowers / +2 EV | Purple/pink petals remain separate from green foliage. Native petal structure is visible; +1 makes pale petals brighter and less colorful. The strong magenta direction is authored, not established stock accuracy; this is not the old clipped-white lamp defect. |
| Boat/beach / +2 EV | Cyan shallows, deeper blue sky, pale boat and sand separate across exposures. The selected native crop samples sky/noise, not the white canopy; canopy evaluation here is overview-only. No claim of native clipped-highlight recovery. |
| Portrait anchor / +1 EV | Same accepted tonal foundation and profile; skin, hair and background remain usable through the bracket. The native skin crop retains texture. These are not brightness-matched exposures. |
| Kayak / attempted +2 EV | RAW identifies `OM Digital Solutions`, `OM-5MarkII`. Exact technical DCP is absent in both installed search roots. The ProgramData collection has OM-5, OM-1 Mark II and OM-3, not OM-5 Mark II. No camera/profile substitution or TIFF fallback was used. This camera still needs explicit onboarding. |

Post-run audit rechecked native records with the tightened source-coordinate and
profile checks. At all **45 overview sample positions**, viewed Y increased in
order across the three film exposure brackets. No reviewed output required PNG
range clamping (maximum correction 0). These are sampled checks, not a proof of
global monotonicity or a perceptual quality score. No new banding, dark outline
or detached glow was seen in the inspected evidence. No spatial effect was added.

No neutral ramp or per-camera radiometric calibration was inferred from these
photos. Broader mixed light, darker skin, extreme colored highlights and other
stock families remain unqualified. Do not keep retuning the accepted profile on
these same subjects to disguise those coverage limits.

## Runs And Retention

- `test-outputs/finished-look-subjects-20261127`: embedded-preview subject sheet
  and source/geometry inventory, under a 1 MiB cap.
- `test-outputs/finished-look-holdout-20261127`: first master **failed** on the
  missing Olympus technical DCP after completing surfboards, guitarist and Fuji.
  Surfboard/guitarist reports and images remain authoritative completed cases.
- `test-outputs/finished-look-holdout-final-20261127/report.json`: completed with
  the explicit Olympus unsupported entry; references the two completed cases,
  rerenders the Fuji crop and renders boat/portrait. **132.53 seconds**, 32 MiB
  cap, **27.05 MiB peak**. No repeat surfboard/guitarist decode or PNG duplication.
- Original Fuji crop landed on background. Corrected coordinates are in the
  committed manifest; the old master retains its original manifest. The initial
  Fuji overview was hash-identical to the retained final overview. After review,
  only that duplicate PNG and the superseded background crop were removed from
  the exact checked owned directory. Initial Fuji measurements/reports remain;
  its old PNG paths are deliberately unavailable, not new visual references.
- All **60** PFM proxies from six successful decodes (including the Fuji repeat)
  were pruned after validation. Zero PFMs remain in either new photo run.
  Reviewed images remain at the directories recorded by `evidence_directory`.

No source photo, user render, old accepted reference, active build or environment
was deleted or changed. The approved profile and original target JSON are unchanged.
Final research occupancy is **995.27 MiB / 1 GiB**, with **18.42 GiB free on D:**.
Compact retention remained within the existing cap; no environment clone or C: spill.

## Tests And Reproduction

All **11 native suites pass**, 32.33 seconds, without changing/rebuilding native
code. **369 research tests pass, zero failures/errors/skips**, in 98.09 seconds:
`test-outputs/finished-look-regressions-20261127/report.json`.
New tests cover manifest safety, exposure/profile ownership, missing brackets,
source-coordinate integrity, qualification before production, explicit unsupported
reporting and verified reuse including chained reuse. Existing legacy app/export
failures from implementation 18 remain separate; no app qualification is claimed.

From `D:\Codebases\DFEE`, choose new output names and check storage first:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/look-review-NEW --limit-mib 38 -- $py tools/finished_look_reference.py --output test-outputs/look-review-NEW --corpus docs/scene-to-film/finished-look-corpus-v1.json --qualification test-outputs/finished-tone-native-20261127/verification/report.json
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py run --output test-outputs/look-tests-NEW --limit-mib 16 -- $py tools/run_engine_regressions.py --output test-outputs/look-tests-NEW --group research
python tools/research_storage.py status
```

For the documented read-only reuse, append
`--reuse-completed test-outputs/finished-look-holdout-final-20261127/report.json`.
The explicit unsupported case is retried, not silently treated as successful.
Optional subject inventory: use `--inventory E:/new_raws` instead of corpus and
qualification, through the guard with a 1 MiB cap. No local server is needed.
At current aggregate occupancy, a fresh full batch may need pruning of unrelated
regenerable evidence first; do not enlarge the 1 GiB cap or spill onto C:.

## What Is Actually Left

The **local tone/color prototype** now has a useful frozen appearance and a repeatable
holdout gate. Close this particular tuning exercise. The remaining production and
spatial gates below are separate from acceptance of these reduced renders.

Next assembly work is spatial character: bounded acutance/softness, then reuse and
qualify grain/halation/bloom with shared geometry and off/on comparisons. This needs
its own reviewed implementation scope; do not sneak a clarity or glow operation
into this frozen color profile. Exposure placement, mixed-light/film-balance
behavior, alternative stock families, full-resolution preview/export consistency,
performance and versioned app/persistence integration remain explicit gates.
The [engine checklist](engine-build-status-01.md) remains the completion authority.
