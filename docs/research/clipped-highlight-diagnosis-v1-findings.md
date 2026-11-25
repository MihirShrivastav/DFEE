# Purple Lamp: Cause Verdict

Date: 2026-11-25. Branch: `scene-analysis-v2`.

**Accept the diagnosis. HOLD the photographic baseline and any correction.**
No application rendering behavior, saved edits, stock defaults, film effects or
source/reference images changed. Camera-to-film work remains paused pending a
separately reviewed handling policy for unreliable highlights.

## Confirmed Mechanisms

1. **Registration is exact for this RAW.** LibRaw's actual crop is 4894x3264,
   offset (30,12) into the RAW, stride 5120 codes. All **15,974,016 CFA sites**
   match the cropped raw2image buffer; code and X-Trans phase mismatches are zero.
   Local black-corrected footprints match the actual pre-scale observer. The
   complete instrumented replay matches all **47,922,048 camera channels** exactly.
   This replaces the older audit's approximate alignment for the new trace;
   the old general-purpose ROI field remains unchanged for backward compatibility.
2. **The plateau predates color conversion.** The selected core at output
   (3425,374), RAW (3455,386), has 36/36 local CFA samples equal to **4094**.
   Actual black correction maps them to **3839**. Original metadata white is
   **4095**, local nominal-minus-observed-black is **3840** (derived: 4095-255), and this decode's adjusted
   scale maximum **3839**. Measured pre-scale channel maxima are [3839,3839,3839];
   integer output ceilings are [65535,65535,65535]. Do not conflate these domains.
   Metadata linear_max is absent (zeros), not a measured per-channel white point.
   Across the authored lamp-core ROI, **48,116 of 123,137 decoded pixels** reach
   all three output ceilings, agreeing exactly with the preceding audit.
3. **The technical transform treats the plateau as valid color coordinates.**
   The all-ceiling core is camera RGB [1,1,1]. This is NOT the camera's declared
   neutral. WB-only diagnostic gains are [1.857616,1,1.708609]. The applied matrix
   maps the core directly to ProPhoto **[1.605601,0.728903,1.879725]**, already
   purple before ACES, sRGB gamut mapping, film development, bloom or halation.
   WB is embedded in that matrix; the real path does NOT divide by white and
   then apply the same WB-containing matrix a second time.
4. **Known clipping reproduces the effect without demosaicing.** The 52 authored
   neutral/colored ramp pairs use the existing technical characterization and
   selected Adobe Standard profile. A neutral exposure E uses camera coordinates
   `E * camera_white`; these stay neutral while unclipped. Green clips above E=1,
   blue above E=1.708609, red above E=1.857616. The neutral sequence then becomes
   purple and ultimately constant even as authored exposure continues increasing.
   This establishes a sufficient mechanism, not the actual lamp's missing exposure.
5. **The old camera-white cap masks color failure, not missing exposure.**
   Independently applying `M * min(camera, camera_white)` maps the ceiling core to
   [1.000118,0.999952,1.000248], without any tone/look processing. At -2 EV the
   viewed core is flat gray, not restored highlight structure. The cap also
   changes **7,553 channels in decoded non-ceiling pixels** of the red-signal crop,
   **231** in the sign crop and **1,558** in each overlapping lamp crop.
   These counts are channels, not pixels; overlapping lamp crops are not independent.
   Not reaching a decoded ceiling does not itself prove sensor reliability, but
   neither does exceeding camera_white establish clipping. A blanket cap is not
   qualified to preserve valid colors.
   There is also an unambiguous authored counterexample: the red ramp at E=1.5
   has camera values approximately [.726738,.270000,.087791], all below its known
   ceiling one. Its red channel nonetheless exceeds camera_white red (.538324),
   so the cap would alter this known-unclipped colored exposure.

The current technical baseline has no qualified clipping-aware interpretation
between this bounded camera decode and its otherwise valid linear transform.
That omission exposes damaged/indeterminate channel ratios as a false photographic
color. Calling the purple simply an unavoidable RAW limitation was incomplete.

## Ruled Out As The Primary Cause

- Crop or CFA phase error in the traced night regions: exhaustive registration passes.
- Simple RGB channel-order reversal: LibRaw descriptor is RGBG; output RGB replay
  matches exactly. The fourth observed internal lane is not a fourth display color.
- Prior WB / simple double-WB mistake: requested user gains are unity, camera/auto
  WB are disabled, source-WB-applied is false, and scaled pre_mul is [1,1,1,1].
- A matrix that cannot normalize its declared neutral: `M * camera_white` is
  [1.000118,0.999952,1.000248]. The small residual is the existing PCS/profile white
  convention, not remotely the [1.61,.73,1.88] core error. This does not certify
  the entire profile or its real-world illuminant calibration.
- Tone/look or baseline-exposure settings in the technical transform: mutations
  leave synthetic technical samples bit-exact. The output integer LUT is identity.
- ACES or display gamut mapping creating the initial purple: it is measured before
  viewing. ACES does affect its displayed appearance, not its upstream origin.
- Demosaicing overshoot as a necessary cause of the flat core: the source footprint
  is already a plateau, and no-demosaic authored clipping reproduces the color shift.
  Boundary interpolation artifacts remain a separate concern, not ruled out globally.
- Halation, grain or a late red-object detector in this test: none are applied.

## Remaining Uncertainties

- A 4094 plateau is observed; **physical sensor saturation is not verified**.
  Sensor electronics, RAW encoding/processing and exact channel ceilings are not
  calibrated. The 65535 processing ceiling is not proof of a physical sensor limit.
- The original lamp brightness, spectrum and true neutral/chromatic appearance
  cannot be established from these plateau codes. A chosen neutral result would
  be a rendering policy, not recovery of measured white light.
- As-shot WB is a relative camera convention, not a measured local lamp illuminant.
  Profile consistency does not establish radiometric or spectral accuracy.
- The partial boundary sample (3425,427) is [1,1,.949187] and maps to
  [1.606537,.756704,1.773936]. Source ratio loss, interpolation, integer clipping
  and the viewing transform can all influence narrow boundary colors. This run
  does not qualify a reconstruction algorithm or a full demosaic confidence map.
- The nearest non-ceiling lamp sample (3433,448) is warm:
  [1.040246,1.037607,.675188] in ProPhoto. It does not prove the clipped core had
  the same spectrum. Do not extrapolate its color or brightness automatically.

## Manual Image Review

Opened all seven comparisons at native source-pixel scale: lamp core, partial
boundary, surrounding light, red signal, red sign, blue sky, and authored ramps.
Rows are technical view EV -2/0/+2; columns are technical ACES, cap-only ACES and
the existing Adobe-compatible production render fixed at its original 0 EV.
The last column is deliberately NOT an exposure-matched reference or ground truth.

- Flat, sharply bounded purple lamp persists in every technical view. A darker
  view cannot undo the plateau. Cap-only comparison is neutral but still flat.
- Thin colored transitions remain around the lamp occlusion/metal edges even in
  the cap comparison. These are not accepted as a solved boundary treatment.
- Red sign and sky remain visibly colored. Sky is exactly unaffected by the cap;
  sign changes concentrate near its bright edge. The red signal's bright bicycle
  markings change from yellow toward a duller/greenish yellow under the cap.
- The existing production render is much brighter and clips the lamp to white;
  its tone/exposure/look processing prevents using it to infer recovered radiance.
- The synthetic neutral sequence visibly changes to pink/purple only after known
  channel clipping. Authored valid red, blue and magenta remain distinct controls.

Numerical passes do not make the technical lamp photographically acceptable.
The diagnosis gate is closed; the appearance/reliability gate is still HOLD.

## Evidence And Reproduction

See [contract and startup commands](clipped-highlight-diagnosis-v1.md). Authoritative
final evidence: `test-outputs/lamp-diagnosis-reviewed-20261125/report.json` and
`native/report.json`, with seven PNGs, input/profile/executable hashes, scalar
stage values and local CFA codes. The producer removes 24 regenerable float crops
(42,467,664 bytes) after round-trip/independent conversion checks; its retention
manifest explicitly records their absence. Do not assume those PFMs still exist.

The earlier `lamp-diagnosis-20261125` attempt failed on a Windows atomic-report
replacement sharing violation while the report was being read. Its compact failed
reports remain; its 24 owned float crops were pruned (42,467,664 bytes).
Bounded retries now tolerate brief permission-denied replacement failures.
`lamp-diagnosis-final-20261125` was a successful pre-review run. The authoritative
rerun additionally names absolute RGB error correctly and checks normalized camera
chromaticity distortion independently; it is not an algorithm or appearance sweep.
All seven authoritative PNG hashes equal that pre-review run. Its duplicate PNGs
were then pruned (11,234,516 bytes); its compact reports/hashes remain, but its
comparison filenames are historical, not additional currently available images.

Final test counts, storage record and separate manual decision are recorded in
`clipped-highlight-diagnosis-v1-review.json`. No visual baseline was reapproved or
overwritten. The next gate is a reviewed correction design, not app promotion.
