# Film-Record Representation Review

Date: 2026-11-19. Branch: `scene-analysis-v2`.
Status: B1..B3 approved and implemented. B1/B2 validated; B3 qualification stopped
on the declared solve deadline, with no complete accuracy verdict. B4 not started.
Results: [worklog](film-rendering-worklog.md#col-01b-b3-qualification-stop).
Commands/API: [RAW context](raw-context-v1-contract.md) and
[uncertainty/recovery](film-record-uncertainty-v1-contract.md).
Predecessor: `19a451c`, [COL-01A contract](film-record-benchmark-v1-contract.md).

## Recommendation

Do not replace the rejected matrix with another hand-fitted matrix, an opaque
neural network, or a full-image spectral solver. First preserve and audit the RAW
context already available, measure conditional spectral ambiguity, then compare
ONE established offline recovery method against the unchanged COL-01A reference.
Only a passing result earns a separate compact-native-runtime proposal.

This is a bounded engineering study, not a promise to recover the actual spectrum
or reproduce measured Portra. No chart captures are available. No additional
camera calibration, film development, dye model or output identification follows
from using a more sophisticated representation.

## What The Current Code Actually Retains

| Stage / source | Verified behavior | Consequence |
| --- | --- | --- |
| `src/dcp_developer.cpp:decode_raw` | LibRaw camera output, WB disabled with unity user multipliers, 16-bit integer memory image, converted to float | This is processed/demosaiced camera RGB, not untouched CFA values or an unrestricted float sensor decode |
| `RawInput` in `include/dfee/dcp_developer.hpp` | Camera RGB, as-shot neutral, camera identifiers, optional fallback profile and baseline tag | Useful source context exists before technical development |
| `develop_scene_linear` | Computes white xy, profile interpolation weight and camera white; applies a finite nonsingular 3x3 transform plus explicit exposure | No tone/look table or working-RGB clamp in this stage; signed and above-one working coordinates survive |
| `SceneLinearRaw` | Returns RGB, exact applied matrix, profile-source label, explicit EV and extrema/counts | Does NOT return the neutral, computed xy, interpolation weight, profile matrix identities or decode scale history |
| `develop_scene_linear_file` | Selects installed Adobe Standard v2, else embedded/LibRaw matrix fallback | Profile source is recorded, but its name alone does not fix exact matrix provenance |
| `tools/dfee_scene_linear.cpp` | Writes applied matrix to its JSON report | Some transform provenance is already exposed; do not reimplement that facility |
| `tools/dfee_density_preview.cpp` | Reports profile label and relative-WB domain, but not the applied camera matrix/neutral/xy | Density-preview artifacts lack some context needed for an illumination-conditioned study |
| `NativeRawMetadata` / `raw_decode.cpp` | Separate decode path records camera WB multipliers | Do not equate these separate metadata objects with context currently returned by the research entry point |
| `ImageStateAnalyzer` | Exposure/hue/chroma occupancy, tonal/spatial descriptors, provenance and confidence indicators | These are pixel observations, not measured material reflectances, illuminant spectra or camera spectral sensitivities |

Paths above are relative to `cpp_engine/`. Existing scene-linear tests verify
linearity, signed coordinates and look/baseline independence. They do not yet
establish an inverse-transform error budget or actual sensor clipping provenance.

### Correcting The White-Balance Explanation

For this stage, `working = A * decoded_camera`. If A is well-conditioned and its
exact applied value is retained, inversion can recover the decoded camera RGB
within floating-point error. White balancing is not inherently irreversible.
Even the white normalization/clamps used while constructing A do not destroy its
algebraic invertibility once that applied A is known. They do affect interpretation
of the inferred white; record them rather than claiming an exact illuminant.

Distinguish THREE limitations:

1. **Earlier decode loss:** bounded integer output, quantization, demosaicing and
   any clipping/normalization performed by LibRaw cannot be undone by inverting A.
   An above-one ProPhoto value is not proof of recoverable sensor headroom.
2. **Context not propagated:** selected WB neutral, derived white and profile/decode
   provenance can be retained cheaply. This is a tractable engineering problem.
3. **Spectral underdetermination:** three camera measurements do not uniquely
   determine hundreds of spectral samples. Inverting a color matrix does not
   supply camera sensitivity curves or reconstruct an illumination SPD.

[Adobe DNG 1.7.1](https://helpx.adobe.com/content/dam/help/en/camera-raw/digital-negative/jcr_content/root/content/flex/items/position/position-par/download_section_733958301/download-1/DNG_Spec_1_7_1_0.pdf)
defines the selected neutral and camera/PCS transformations. WB selection is not
a measured light-source spectrum. [LibRaw's documentation](https://www.libraw.org/docs/API-datastruct-eng.html)
likewise describes as-shot and daylight multipliers and colorimetric matrices,
not spectrometer measurements. Audit the installed LibRaw version/source when
mapping these fields; do not infer spectral sensitivity from `cam_xyz`.

## What The Failed Matrix Does And Does Not Show

COL-01A remains valid: one constrained candidate failed its declared gate. That
candidate minimized linear exposure MSE, whereas acceptance used log exposure
error; the objectives weight patches differently. Nonnegative sum-one rows also
restrict each output to a convex combination of the three ProPhoto components.
These restrictions are not physical sensitivity laws in a ProPhoto basis.

Therefore rejection is NOT proof that every 3x3 fit, every RGB model or every
nonlinear approximation fails. Do not reinterpret a new loss or relaxed constraint
as the same preapproved candidate, or tune repeatedly against the held-out set.
The signed diagnostic also is not a bound on the best attainable EV error.

The tungsten stress has a second, independent mismatch: white-balanced neutral
inputs are equal across illuminants, but film targets deliberately retain the
illuminant response using fixed D50 gains. Any single transform that preserves
all neutral inputs identically must miss some such targets. Neutral response
under a declared illuminant should be its film reference white, not forcibly D50
gray in every condition. The positive output must not secretly neutralize that
spectral mismatch to pass a material gate.

## External Approaches Reviewed

Sources checked 2026-11-19; method suitability below is our engineering inference.

| Approach | Benefit | Constraint / decision |
| --- | --- | --- |
| Another global matrix or polynomial | Small native cost | Cannot resolve metamer ambiguity; unsafe signed extrapolation; no rescue fit in this task |
| Known-illuminant smooth spectral recovery | Explicit nonnegative spectrum, independently reprojectable | Chooses a prior-dependent spectrum, not the true one; offline comparator recommended |
| Compact spectral basis / NNLS | Positivity and compact coefficients | Basis limits spectral gamut and imposes a corpus prior; defer until the ambiguity/comparator report exists |
| Illumination-conditioned LUT | Predictable runtime and no spectral image planes | Needs a justified target, scale/gamut policy and interpolation validation; delivery option, not chosen chemistry |
| Per-pixel camera-to-film spectral fitting | Could use measured camera/film responses | Camera spectral sensitivities and controlled captures absent; defer |
| Learned hyperspectral reconstruction | Can exploit spatial priors | Training/camera/domain bias, GPU/memory/deployment cost, uncertain LED/emissive behavior; reject for this bounded milestone |
| Global scene-statistics-driven stock remapping | Can change appearance adaptively | Histograms do not identify spectra or chemistry; keep analysis separate from record identification |

[Jakob and Hanika 2019](https://rgl.epfl.ch/publications/Jakob2019Spectral)
provide a compact smooth reflectance representation. Compact evaluation does not
eliminate the cost of wavelength integration or establish accuracy for camera RAW.
[Jung et al. 2019](https://rgl.epfl.ch/publications/Jung2019Wide) explicitly address
wide-gamut colors outside the ordinary energy-conserving reflectance gamut; this
is a warning against treating every signed/HDR working RGB as bounded reflectance,
not a reason to invent fluorescence for photographs.

More recent [controlled spectral uplifting, 2024](https://repository.tudelft.nl/record/uuid%3Af4a501da-0617-48a7-99da-06bd0cd33665)
uses constraints and metamer-mismatch structure rather than claiming one true
spectrum. [HDR environment-map uplifting, 2025](https://doi.org/10.1111/cgf.15280)
distinguishes emission from scaling reflectance reconstructions. Neither is a
drop-in photographic film emulator; both support separating reflectance,
illumination and emissive/HDR domains in our review.

The proposed ONE comparator is the smooth nonnegative recovery represented by
[Colour's Meng2015 API](https://colour.readthedocs.io/en/develop/generated/colour.recovery.XYZ_to_sd_Meng2015.html).
Important implementation trap: the reviewed [current source](https://colour.readthedocs.io/en/develop/_modules/colour/recovery/meng2015.html)
defaults to spectral bounds `[0,1000]`, NOT `[0,1]`. Its normalization and chosen
version must be explicitly tested; the method name alone does not enforce bounded
surface reflectance. A future experiment must pin the package/source, supply
explicit bounds/illuminant/observer and independently check reintegration. Do not
silently accept defaults or add Colour to desktop/service dependencies.

## Proposed Bounded Roadmap

### B1. RAW Context And Decode Audit

First implementation commit, after approval:

- Propagate small versioned research context: camera identifiers, applied matrix,
  selected neutral, inferred xy, interpolation weight/calibration IDs, exact
  profile provenance, explicit gain and decoder settings/precision. Distinguish
  selected/inferred/unknown facts; numeric white xy is not a trusted SPD or CCT.
- Add metadata/report fields without changing pixel arithmetic. Reuse existing
  `RawInput`, applied matrix and profile selection, not a second decode stack.
- Measure matrix conditioning and inverse error on synthetic values and current
  two RAWs. Report recovery of DECODED camera RGB only. Test finite/malformed
  context, fallback flags and profile changes; source hashes should identify
  the actual profile/file/version, not merely its label.
- Inspect LibRaw's integer conversion/normalization and clipping boundaries.
  Record unknowns. Do not replace the decoder or promise highlight recovery here.

Exit: existing outputs are unchanged and context is sufficient to reproduce the
technical transform; known/unknown decode losses are documented. If an actual
decoder defect is found, log a separate scoped issue before any rendering migration.

### B2. Conditional Metameric Envelope

Second implementation commit, after approval: use the pinned observer, illuminants,
spectral sensitivity fixture and all 92 COL-01A spectra. Preserve the original
benchmark and target gains. For each source spectrum under each known illuminant:

```text
C(I) r = original_unadapted_XYZ
0 <= r <= 1
minimize / maximize: integral(I * r * S_i) / fixed_D50_record_gain_i
```

Use [SciPy HiGHS linear programming](https://docs.scipy.org/doc/scipy/reference/optimize.linprog-highs.html),
not a handwritten optimizer. C includes the SAME illumination normalization,
observer and quadrature as the benchmark. The true source reflectance is feasible
by construction. Retain original pre-adaptation XYZ; do not impose D50 adaptation
twice. At 1 nm, three records, two extrema, three lights and two tail assumptions,
the finite study has at most 3312 solves, not a full-image spectral calculation.

Report bounds, witnesses, equality/bound residuals, solver status/time, per-record
EV width and max XYZ discrepancy for each witness pair. Componentwise bounds are
not necessarily jointly achievable by ONE spectrum. These are envelopes on a
discretized model with known illumination/exposure, not confidence intervals for
real cameras. Camera-response envelopes require measured camera sensitivities.

Do not infer that an unknown gray-looking surface is a flat gray reflectance. If
a witness needs unusually spiky spectra, show that fact. A smoothness-constrained
envelope would be a separately declared prior, not a measured physical bound.
LED, fluorescent, mixed-light and emissive cases are explicitly outside this
first known-illuminant envelope, not silently represented by D50/D65/A.

Exit: independently verified finite bounds and at least one valid differing-film
response metamer pair if the model permits it. An optimizer failure or infeasible
known source fails the experiment; never omit those cases from aggregate scores.
Predeclare a 10-second per-solve cap, log partial results and stop on unresolved
failure. If the bounded run exceeds one hour, stop for a cost review rather than
quietly reducing samples/resolution. This is an offline budget, not a runtime claim.

### B3. One Offline Recovery Comparison

Third implementation commit, after B2 validity checks, still no app integration:

- Run the single smooth nonnegative comparator on the known-illuminant bounded
  synthetic domain. Explicitly validate units and `[0,1]` bounds; no oracle access
  to the true source spectrum except for scoring. Use the same integration window
  and published-support/tail assumptions, with independently checked XYZ residual.
- Compare known-light context against an explicitly assumed-D50 variant. The
  latter has less information; do not confuse its failures with a true-illuminant
  comparator's representability error. Include neutral targets without per-light
  target renormalization. No inferred SPD from image histogram/WB alone.
- Keep COL-01A identity and rejected matrix as frozen baselines. Score all original
  held-out records/families/scenarios with the same EV floor; report original
  training cases separately. Using this same benchmark is model selection, not
  independent confirmation. Reserve a new fixed family/split before any future
  compact model fitting; do not claim its measured-camera generalization.
- Target at least 20% lower median than identity and no worse p95 on held-out D50
  under BOTH tail assumptions. For the declared known-light comparator require
  no worse median or p95 than identity under D65/A. Report all maxima, exclusions,
  failed solves and per-record regressions even when aggregates pass.
- Require all valid outputs finite/nonnegative; XYZ reintegration absolute max
  residual <=1e-6 on normalized Y=1 scale, reflectance-bound violation <=1e-8,
  fixed-input repeats stable to 1e-8. Check source spectrum lies inside the B2
  record bounds, and recovered records do too within solver tolerance.
- Exercise zero, near-black and explicit gain separately. Bounded reflectance
  recovery is NOT exposure homogeneous by default. For gain tests, use a KNOWN
  scalar exposure outside the recovery; do not estimate albedo by dividing RAW
  RGB by its maximum or claim arbitrary HDR pixels fit the reflectance domain.

One candidate, no hyperparameter search after scoring. A failed gate ends the
candidate, with diagnosis and a go/no-go report; do not reopen toe/coupling/output
brightness. If it passes, run the same patch assay through BOTH native output
views before proposing native representation changes. Those changes still need
their own input-domain/API review; existing matrix guards are not to be bypassed.

### B4. Separate Runtime Decision

Not part of the next approved implementation unless explicitly added later.
Only after B1..B3 evidence: choose direct compact approximation versus a LUT,
with documented treatment of signed/out-of-domain inputs, explicit exposure,
unknown/mixed illumination, neutral response, continuity and safe fallback.
No full-resolution spectral planes or per-pixel nonlinear optimizer in editing.

Candidate table sizes for float3 entries are approximately 0.41 MiB at 33 cubed
and 3.14 MiB at 65 cubed, PER table, excluding allocation/cache overhead. Multiple
illuminants/stocks multiply this cost; a table is not automatically cheaper overall.
There is no selected table resolution/interpolator or measured speed claim yet.
Native release proposal must benchmark p50/p95 latency, export throughput and peak
memory at fixed hardware/resolution/thread settings. Separate decode, preparation,
record mapping, material and output-view costs; compare direct reference versus
compact output on an independent grid. Define numeric/runtime budgets before
implementation, not retrospectively from whichever candidate happens to pass.

## Role Of Scene Analysis

Use existing spatial/tonal/chroma evidence to diagnose where a selected model is
unreliable and to support later explicitly authored spatial effects. It cannot
turn an unknown spectrum into a measured one. Do not infer tungsten solely from
a warm image, skin solely from orange hue, or spectral detail from histogram bins.
No scene-histogram-dependent stock matrix, automatic output gain or classification
network is proposed. Keep chemistry, input representation and output rendering
separately testable.

## Scope And Stop Rules

Approve B1..B3 as the next bounded study, not B4/shipping integration. No UI,
installer rebuild, runtime-default migration, RAW exposure calibration, new stock,
coupling fit or decoder replacement. No chart-capture request is a prerequisite.
Measured-reflectance validation is desirable but remains a separate evidence gate:
verify source rights, wavelength support and normalization before importing a
dataset. BabelColor's published chart averages are not automatically a commercial
redistribution license or a replacement for this user's camera/film captures.

Report/API schema and startup commands must accompany each implementation commit.
This review adds no commands/endpoints or executable changes. Deliverable at the
end of B3 is a reproducible uncertainty/comparison report, one accept/reject result
and a separate runtime recommendation. If evidence remains insufficient, keep the
shipping renderer unchanged and name the missing evidence rather than continue
appearance tuning. Preserve unrelated worktree changes and commit each completed
stage on this branch.
