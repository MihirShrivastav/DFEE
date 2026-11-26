# Implementation 15: Explicit Character Exposure Ownership

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Scope: shared offline character pipeline; no stock tuning or app promotion.

## Diagnosis And Reuse Decision

Implementation 14 deliberately used +1 EV for all five scenes. The earlier
approved placement review used +2 for lighthouse/car/flower and +1 for night/
portrait. The dark lighthouse comparison is therefore not evidence of a broken
decode or a need to brighten every film profile. Its input is processing-ceiling-
relative, not calibrated reflectance, and its review placement was lower.

The existing placement ledger operates **after** the native character response.
That is a valid output-brightness control, but does not place input colors in the
intended material exposure zones. The native renderer already supports pre-look
exposure and selects features after applying it. Reuse that implementation; no
additional camera decoder, exposure solver or histogram normalization is needed.

Research checked for this batch:

- [ACES rendering structure](https://docs.acescentral.com/system-components/output-transforms/technical-details/rendering-overview/)
  distinguishes appearance rendering from display encoding. Keep its pinned
  output transform as one complete renderer, not mere gamma or film chemistry.
- [ACES tone mapping](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/)
  documents the tone curve and a 100-nit reference mapping of scene 0.18 to 10 nits.
  Scene 0.18 is not encoded sRGB 0.18 or a rule to force every image median there.
- [darktable exposure](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/exposure/)
  separates explicit exposure from deliberately requested metering. Reuse linear
  EV and existing area metering, not application code or silent scene matching.

Alternatives rejected: camera-name brightness offsets fitted to Lightroom,
whole-image median normalization, lamp-to-white placement, automatic stock-aware
compensation, post-display gamma lifting and an inverse-ACES creative correction.
None supplies the missing radiometric calibration or reliably preserves intent.

## Implemented Contract

`tools/character_exposure.py` provides `dfee.character-exposure.v1`:

```text
immutable technical scene (existing recorded scene EV)
  -> input placement + creative film EV (one native scalar)
  -> native feature selection and character response
  -> readout EV, identity extra grade
  -> pinned complete ACES viewing transform, view EV zero
```

- **Input placement:** explicitly authored scene-to-look alignment, independent
  of stock identity. It changes exposure-zone membership. It is not a recovered
  camera calibration or an automatic correction for every underexposed scene.
- **Creative film EV:** a separate authored exposure choice before the response.
  Mathematically additive with input placement; their individual values cannot
  be inferred from rendered pixels. Preserve the semantic distinction in reports.
- **Readout EV:** output-brightness choice after the response. It must not be
  used to conceal or reclassify the exposure that the response actually received.
- **View:** the existing pinned ACES config/display/view and processor identity.
  It owns final dynamic-range, viewing chroma/gamut mapping and encoding.
  Local authored material tone is relative look shaping, not a second complete
  scene-to-display renderer. Extra OCIO contrast remains disabled in this contract.

All new controls default to zero. The existing technical scene EV remains in the
source binding and is **not applied again**. Input+film EV is passed once through
the native adapter's existing `film_ev` field; the new ledger names its components
explicitly. Do not reinterpret every historical `film_ev` as camera calibration.

Context replay checks source identity, pixel revision, technical scene EV, stage
order, OCIO/config/processor identity and the external ProPhoto-to-AP0 matrix
(which OCIO's processor ID alone cannot describe). It validates numeric controls and the summed
native range [-16,+16], rejects hidden grading/view exposure and automatic or
stock-dependent placement claims. `display()` consumes an already rendered native
material buffer; it applies only declared readout EV and viewing. The caller must
verify the native pre-character EV against the ledger; the evaluation runner does.

Existing readout-ledger schema and runner defaults are unchanged. Saved readout
placement is **not silently migrated** to pre-look placement: nonlinear film
response makes that a real appearance change, requiring an explicit decision.

## Evaluation Command

`tools/character_placement_reference.py` adds
`dfee.character-placement-reference.v1`, reusing the existing native renderer,
view, metrology, verification and guarded cleanup helpers. Each RAW is decoded
once, then six bounded variants compare early/late placement under identity,
existing exposure-zone control and the new shared foundation response.

Review-only placements are declared, not inferred: lighthouse +2, night +1,
car +2, portrait +1 and flower +2 EV. The same total EV is used within each pair;
creative film EV is zero. These values live in the evaluation corpus, not the
engine's default or a camera-name table. Explicit CLI overrides are supported.

Identity early/late display must agree within 3e-6; with the integer EV corpus
the power-of-two scaling is particularly well controlled. Nonlinear character
pairs may differ and are measured, not forced to match. Nine deterministic sample
traces per overview expose scene/output/readout/display coordinates. Reports
separate numerical completion from actual visual review.

Run from `D:\Codebases\DFEE`, using a new output child:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/character-placement-new --limit-mib 96 -- $py tools/character_placement_reference.py --output test-outputs/character-placement-new
python tools/research_storage.py status
```

Optional: `--cases daylight flower --placement daylight=2 --placement flower=2`.
No service, endpoint, installer or new dependency was added. Research retains only
compact JSON and reviewed PNGs; source RAWs remain read-only and PFM proxies are
removed with provenance recorded after successful case validation.

## Findings And Decision

Retained evidence: `test-outputs/character-placement-20261127`. Five RAWs completed
sequentially in **191.042 seconds**, without another native build or environment.
Every identity early/late comparison was **exactly zero difference** on all
overviews and both crop grids. This isolates processing order from a duplicate EV
or changed output-view bug.

Nonlinear early/late differences in encoded display RGB (mean absolute error,
not a perceptual quality score):

| Scene | Exposure-zone control | Foundation response |
| --- | ---: | ---: |
| Lighthouse | 0.004421 | 0.011768 |
| Night | 0.000741 | 0.003579 |
| Reflective car | 0.003794 | 0.009760 |
| Portrait | 0.002998 | 0.006659 |
| Flower | 0.004468 | 0.013698 |

The night foundation maximum difference is 0.100557 despite its small image mean;
do not call processing order irrelevant based on average error alone. These
measurements establish noncommutativity, not that early processing is prettier.

At lighthouse sky proxy (384,102), the identity's early exposed Y is 0.283478,
versus 0.070870 when placement is late. Both final identity images have diagnostic
display L=0.549336. Under the exposure-zone control, display C/L differs (early
0.068176, late 0.073411). The same final nominal brightness is not the same
exposure-zone input. This measurement uses the documented D65 metrology, not a
claim that these samples are known physical reflectances.

Actual review included all five overviews, the night lamp crop, portrait cheek
crop and reflective chrome crop. Lighthouse/car are brighter at +2 than the
previous +1 controls; no decode change was needed for that comparison. Flower
shows stronger petals/sky under the generic foundation response but still no
stock-specific cyan-blue mapping. Skin remains too orange under its global chroma
curve. Night retains the existing clipped lamp boundary, noise and unknown source
brightness. No new spatial glow was added. Early placement does not fix those
separate color/reliability issues.

Overview final PNG clamp deltas are zero except a 0.000006676 night overshoot;
large color/tone differences are not explained by final PNG range clipping here.
The first-run crop annotations were too wide; row/column identities are still
unambiguous from the overview and JSON. The runner now uses shorter labels checked
against actual font metrics; no RAW re-decode was spent solely on annotation.
Original producer hashes remain intact rather than being silently rewritten.
The final guard also binds the external conversion matrix and OCIO/config identity;
the first producer report already retains those in its full top-level view record,
but its older per-output context is not a replay ledger for the stricter final API.
These validation/annotation changes do not change exposure or rendered pixels.

Validation: **220 reference tests passed** on the final code, including nine
exposure-context tests and crop-label font metrics. **11/11 native CTest targets
passed** unchanged. Tests
cover fractional/integer EV scaling, technical scene EV not reapplied, black/
signed/HDR samples, immutable buffers, replay/source/view/order validation, summed
range rejection and hidden-grade rejection. No required suite was skipped.

All generated PFM proxies were pruned with sizes/hashes retained. Aggregate research
after the batch: **576.42 MiB**, free workspace volume **19.34 GiB**. This session
retains about **25.72 MiB**; source RAWs, reference images and active builds untouched.

**Accept the scoped offline ownership contract.** For the next profile-authoring
batch, select and record input placement first, author exposure-dependent response
against that placed scene, and begin with readout EV zero. Keep creative film EV
separate and bracket it deliberately. ACES remains the fixed complete viewing
reference; do not add inverse-view compensation or another whole display mapper.

Input placement remains manual/declared, defaults remain zero, and photographic
intent is not automatically calibrated. The corpus's +1/+2 choices are test
conditions, not runtime rules. Historical readout edits are not migrated. This
closes the shared stage-ownership gate, **not** the stock-appearance or app gate.

Next: author Portra's own exposure/hue/chroma/lightness targets using the delivered
controls and fixed conditions. Review skin, petals, greens, cyan-blue trajectories,
neutrals and highlight compression together. No new general solver or additional
exposure infrastructure is needed before that bounded stock experiment.

## Remaining Boundaries

Do not treat early placement as calibrated exposure or select a universal positive
EV from these five pictures. Per-pixel capture reliability, sRAW, spatial effects
and app integration remain separate open tasks. No generic test recipe is accepted
as Portra or any other stock.
