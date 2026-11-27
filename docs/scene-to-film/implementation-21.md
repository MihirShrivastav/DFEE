# Implementation 21: Authored Readout Grain Integration

Date: 2026-11-27. Branch: `scene-analysis-v2`. Offline only.

## Decision And Plain-English Summary

**Accept the isolated grain adapter and default candidate for further offline
assembly; hold app/default promotion.** Flower, portrait and night overviews and
native crops were inspected. The accepted scene tone/color profile is unchanged.

We reused the existing improved grain generator, rather than invent another noise
model. Grain is subtle at the default in reduced previews, visible in native
crops, and clearly stronger at extreme settings. Turning it off is exact. This
adds a separate readout-texture stage; it does not change RAW decoding, reconstruct
highlight detail or silently clip the scene before film rendering.

Halation and bloom are **not integrated by this milestone**. The user requested
**Kodachrome 64 after grain, halation and bloom**, which is now the explicit order.
Acutance/softness and app/export integration remain separately tracked gaps.

## Audit And Reuse Decision

The old stages are not safe drop-ins for the new signed/HDR ProPhoto pipeline:

- `FilmRenderer::apply_acutance_shaping` clamps Oklab lightness and always adds
  a small middle-band boost. It is not an identity-default, signed/HDR-safe stage.
- `apply_filmic_grain_region` clamps incoming RGB to `[0,1]` and uses linear sRGB
  luminance coefficients. Passing new scene coordinates to it would lose data and
  misinterpret the working space.
- Legacy halation still uses late screen blending and bounded-color compositing.
  The retained exposure-first transport reference remains separate; its synthetic
  development was rejected, not an integration-ready film renderer.

Research revisited [IPOL's film-grain reference](https://www.ipol.im/pub/art/2017/192/),
which offers resolution-independent Monte Carlo rendering but whose reference
implementation is GPL-3.0-or-later. Do not introduce that code into the shipping
engine by accident. The current task does not establish a quality/performance or
licensing need to replace our accepted field generator. Reuse the repo's existing
implementation and its explicit native-coordinate/AREA projection APIs.

Chosen scope: **authored readout texture**, not density fluctuations inside a
claimed emulsion simulation. Extending the old renderer directly to signed/HDR
material coordinates would require a separately qualified response model. That
is unnecessary for this practical texture integration and was not done here.

## Processing Contract

```text
immutable technical scene, signed/HDR ProPhoto/D50
  -> unchanged placement + frozen scene tone/color look
  -> sole pinned ACES display processor (already encoded sRGB)
  -> explicit display-boundary normalization for tiny CPU transfer overshoot
  -> sRGB decode to bounded linear sRGB/D65
  -> existing deterministic density-based grain application
  -> sRGB encode for output
```

With strength zero, return the **original encoded ACES buffer exactly**. There is
no inverse/forward transfer round trip in that bypass. Active grain has one decode
and one encode; this is not encoding the OCIO result twice.

The adapter accepts only finite bounded linear display RGB. Signed/HDR scene data
is rejected, never repaired with an implicit clamp. The frozen scene is kept
independent and immutable. Grain does not retune the tone curve, palette, casts,
camera WB, film exposure or ACES view.

The scalar grain field is prepared in the original oriented full-frame dimensions.
Whole-frame previews use the existing AREA-integrated field; native crops use
the same field at their true integer source origin. No crop-width regeneration,
preview reseeding, image-brightness seed or variance renormalization. Source ID is
the first 64 bits of the RAW SHA-256 interpreted as an unsigned integer, with zero
replaced by one; user seed is explicit. Print stock/view/readout EV do not reseed.

Projection integrates the field, **not the subsequent nonlinear grain response**.
This is not a proof of exact downsampled-full-render equivalence. Arbitrary zoom,
rotated/cropped preview projection and final app/export parity remain open.

Controls in [the authored candidate](readout-grain-v1.proposed.json) reuse only
legacy Portra grain settings: strength .34, size .48, chroma .15, target-PGI control
45 and its envelope/structure settings; roughness .5 is explicitly authored.
No old tone/color profile was imported. The PGI control is not a newly measured
print-grain index in this output domain. Legacy under/overexposure-named controls
remain constants shaping the tonal envelope, not recovered film exposure.
No automatic camera-ISO scaling, source-noise suppression or spatial texture
masking was added. The scene already contains camera noise; grain adds to it.

## Implementation And Tests

Research-only `cpp_engine/tools/readout_grain.hpp` validates domain, controls,
identity, full-frame/ROI bounds and preview aspect. It delegates generation,
projection and application to `FilmRenderer`; production renderer source is
unchanged. `dfee_readout_grain_reference` adds versioned JSON jobs and exact PFM
round-trip checks, with a native self-test. It links the existing active build;
there is no shipping dependency or new environment.

Native checks cover exact off, deterministic repeat, explicit reseed, source
immutability, strength response, native crop equality, mono neutrality, projected
variance reduction, mean shift and invalid signed/HDR/nonfinite/geometry/control
inputs. On the synthetic gray fixture: native linear RMS .015741, projected RMS
.002140; mean change **1.62e-7**. This fixture uses disclosed assay controls, not
measured Portra and not a photographic accuracy score.

All **12 active native suites pass**, 30.81 seconds. Six focused Python tests pass.
The broader research suite passes **375 tests, zero failures/errors/skips**, in
83.29 seconds: `test-outputs/readout-grain-regressions-20261127/report.json`.
Nested storage-guard rejection messages are intentional test fixtures, not an
outer-session failure. Aggregate remained 1002.15 MiB after regression completion.
Legacy Python app/export failures are not claimed fixed; no desktop smoke test,
installer change or saved-edit migration was performed.

## Issues Caught And Fixed

1. **OCIO display roundoff:** flower output reached `1.0000066757202148`.
   Independently applying the pinned OCIO linear-Rec.709-to-sRGB transfer to `[1,1,1]`
   reproduces that exact value. This was not a purple-highlight or scene-clipping
   defect. The explicit post-view boundary projects only overshoot within `2e-5`,
   reports original extrema/counts/delta, and rejects larger excursions. Grain-off
   retains the original encoded values. No scene whitening or view change.
2. **Unsigned identity validation:** portrait source ID `14996791225560277155`
   exposed unsafe mixed signed/unsigned JSON comparison in the new adapter.
   Replaced it with typed integer validation; high-bit IDs stay intact. Added a
   native regression, plus rejection of zero, negative, boolean and floating IDs.
   No truncation, new seed or changed RNG/texture algorithm.
3. The Python harness now propagates native stderr into the failure record, rather
   than hiding the cause behind a generic subprocess exception.

## Actual Image Review

Each retained image is a fixed 2x2 comparison: Off / Default on top, Strength 2 /
All max below. Strength 2 holds size/roughness fixed. All max uses strength 2,
size 2, roughness 1. These extremes demonstrate control range, not recommended
stock defaults or validated real-film texture.

| Case | Inspected result |
| --- | --- |
| Flower | Default is quiet in the overview and visible on native petal surfaces. Strength-only increases fine texture; All max is conspicuously coarse/clumped. Whites remain comparatively quiet. No new hue shift, glow or sharpening was added. |
| Portrait | Default retains facial modeling and fine skin/hair detail. Native ear/jewelry crop shows the grain clearly. Extreme coarse settings can look mottled; they are creative extremes, not the naturalness target. |
| Night | Default adds modest texture to existing camera noise. Strong settings become visible on signs and source surroundings. Saturated lamp core remains featureless/quiet rather than acquiring invented recoverable detail. This is not a halation fix. |

All six off outputs have **encoded RMS difference exactly zero**. Overview encoded
RMS for default / strength 2 / all max respectively:

| Case | Default | Strength 2 | All max |
| --- | ---: | ---: | ---: |
| Flower | .003884 | .012259 | .048469 |
| Portrait | .001876 | .005529 | .027288 |
| Night | .000927 | .002856 | .011418 |

These are differences, not quality scores. The three images do not establish
universal grain realism, capture-noise discrimination or exact preview/export parity.

## Evidence And Retention

- `readout-grain-20261127`: first master **failed** at the display-boundary check.
  Its completed flower native decode was reused read-only for the corrected view;
  source observations were not decoded again to fix transfer handling.
- `readout-grain-final-20261127`: master **failed** at portrait identity validation.
  Its completed `flower/report.json`, two flower comparisons, grain worker report
  and settings remain valid case evidence. Do not present that master as complete.
- `readout-grain-identity-probe-20261127`: compact failed diagnostic exposing the
  exact unsigned-identity validation message; not a successful photo run.
- `readout-grain-skin-night-20261127/report.json`: **complete**, portrait and night,
  31.78 seconds. Corrected worker handles the high-bit portrait identity. Field
  generator/application unchanged from the completed flower; only CLI validation
  and Python error reporting changed. Each report retains its actual executable hash.
- Reviewed comparisons/reports total about **6.79 MiB** across the latter photo
  directories. All PFM intermediates, including the earlier failed-run buffers,
  were pruned after review/validation. Zero PFMs remain in these new photo runs.
  Retained request files deliberately point to pruned regenerable floats.

The explicit cleanup removed only named files under checked guard-owned roots,
without junction traversal. No RAW, supplied image, accepted old comparison,
catalog, preset or active build was deleted. Final aggregate before the regression
report was **1002.15 MiB / 1 GiB**, with 18.40 GiB free on D:. Session peaks stayed
within the declared 24 MiB cap for corrected runs (about 19.70 and 16.56 MiB).

## Reproduce And API

Schemas: controls `dfee.readout-grain-look.v1`, native request
`dfee.readout-grain-request.v1`, native report `dfee.readout-grain-reference.v1`,
photo report `dfee.readout-grain-photo.v1`. Native request contains `full_wh`,
positive unsigned `source_id`, nonzero `seed` and `jobs`. Each job declares an ID,
float-PFM input, `whole-frame-area` or `native-crop`, origin and grain controls.
Existing output paths are rejected. This is an offline API, not a server endpoint.

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_readout_grain_reference --parallel 2 -- /v:q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/grain-photo-NEW --limit-mib 24 -- $py tools/readout_grain_reference.py --output test-outputs/grain-photo-NEW --cases flower portrait night
python tools/research_storage.py run --output test-outputs/grain-tests-NEW --limit-mib 16 -- $py tools/run_engine_regressions.py --output test-outputs/grain-tests-NEW --group research
python tools/research_storage.py status
```

Check aggregate headroom before rerunning; at current occupancy a fresh 24 MiB
batch needs some regenerable evidence pruned first. Do not enlarge the aggregate
cap or spill to C:. `--native-evidence CASE=PATH` can reuse one completed native
report/transport/PFM set before its proxies are pruned; it checks source identity,
camera route, profile, exposure and ROI and leaves that evidence read-only.

## Next Gate

1. **Grain:** delivered offline adapter/controls and actual-image review. App and
   full-resolution nonlinear sampling qualification still held.
2. **Halation + bloom:** next. Use exposure-first sources and declared full-frame
   geometry before the local film look, with zero-effect equality and separate
   off/on evidence. Do not transplant legacy screen blending, red-object promotion
   or arbitrary highlight-core subtraction into this path. Reuse the transport
   reference only after its source-domain adapter is explicitly qualified.
3. **Combined spatial review:** hold the accepted tone/color fixed; compare each
   effect alone and together on skin, lamps, signs, reflective colors and foliage.
4. **Kodachrome 64:** the user's next stock once these three effects are reviewed.
   Give it its own reversal tone/color response, not renamed Portra coefficients.

Acutance/softness, film-balance behavior, camera coverage and versioned app/export
delivery remain open on the engine checklist. They have not disappeared because
grain has a working offline stage.
