# FilmLab Develop Panel Specification

**Status:** Product and implementation specification, not shipped behavior.
The current FilmLab renderer and stock profiles remain the foundation. FilmLab
aims for a convincing photographic look, not a claim of measured film chemistry.

## Principles And Current State

The current desktop inspector exposes the existing post-film brightness in
Exposure, and post-film contrast, shadow detail, shadow depth and whites in
Tone. These retain their existing edit keys and renderer behavior. Section
reset includes the controls shown in each section. An on-demand exposure strip
renders three film-exposure previews and rejects stale results. The Finish
section shares existing post-film brightness, contrast, saturation and global
grading controls with their other views, plus print controls. It does not add a
new scan model or reinterpret saved edits. The proposed contrast solver and
additional versioned controls remain unimplemented.

The Color inspector also exposes the existing version-2 film-character palette
and family crossover offsets for seven color families. Hue, intensity and depth
can be edited for all tones or for individual exposure anchors. Neutral
crossover has separate cool/warm and green/magenta offsets at each anchor. These controls
are stock-relative offsets; existing version-1 character edits are preserved and
cannot be changed through this interface. The image picker samples the rendered
preview in single-image view and rejects unreliable neutral or extreme-tone
samples. Stock-reference visualization and calibrated slider-range validation
are still outstanding.

The primary user is a photographer. The compact inspector follows the order
Film, Exposure, Tone, Film Color, Crossover, Grain, Halation & Bloom, Finish,
and Fine-Tune. It remains a scrollable column; tone, palette and crossover open
larger editing surfaces in the Develop workspace. Every section has an edited
indicator, a summary when collapsed, a reset, and a way to compare before/after.
Fine-grained edits have keyboard, numeric and pointer access, accessible names,
visible focus, and non-color-only identification. Pointer drags form one undo
action; cancel restores the initial value. Reset and stock selection are undoable.

The desktop currently requests `filmic_v4` with scene analysis version 2. This
is a partial integration, not the separate ACES research renderer and not a
complete new emulation. It consumes exposure-referenced zones for some color and
crossover work. RAW inputs currently pass through a developed-input path; a film
exposure bracket in FilmLab is not a matched camera/film exposure bracket.
Preview/export dye-stage reconciliation is implemented; remaining differences
from resolution, encoding and other image cases still require review. The
development build exposes correlated grain as an opt-in per-photo switch in
Grain & Light; existing edits default to the existing model. Same-size native
preview/export and desktop photo-change/reset checks pass. Full photographic
and performance qualification across stocks remains open.

Stock defaults are authored starting points, not verified measurements. Existing
film looks remain the baseline for upgrades; no global image statistic may silently
retune a stock's palette. Scene statistics may power explicit assistance and
diagnostics only. No interface claims recovery of clipped data, an inferred
illuminant spectrum, or exact film chemistry.

## Inspector

### Film

- Search and choose a stock grouped as negative, reversal or monochrome. Show
  stock name, type, ISO and a concise description.
- Show representative swatches described as authored profile illustrations,
  not measurements or colors extracted from the selected photograph.
- Film Strength is intended as an overall stock-character control. The current
  `profile_strength` is a tone-curve strength, not an overall blend; retain its
  existing meaning until a new, separately specified overall control exists.
- Section reset removes the user's relative overrides and reveals the selected
  stock defaults. A stock change carries relative palette and crossover edits
  forward, not absolute coordinates from the previous stock.

### Exposure

- Scene placement selects As shot or Auto balanced; show which is active.
- Film exposure adjusts the signal before film response in EV. Output brightness
  is a final-image adjustment and must not modify the film exposure input. Expose
  the existing `exposure` control once, even if accessed from more than one view.
- An on-demand comparison strip displays -1 / current / +1 FilmLab film EV,
  holding every other setting fixed. Selection changes the current edit only on
  explicit activation; previews do not create history entries. Disable with a
  clear reason if previews are unavailable. Never label these camera brackets.
- Push/pull is future work: it requires separately defined development behavior,
  not an alias for exposure or output brightness.

### Tone

- Compact controls expose film contrast, shadows and highlights. The expanded
  graph overlays a stock reference and the current response, with clearly named
  controls for shadow depth, shadow detail, midtone contrast and highlight
  roll-off. Final black and white points are output adjustments, shown separately.
- The stock reference must represent the actual active renderer and settings;
  if a faithful curve cannot be computed, do not display a fabricated curve.
  Negative, reversal and monochrome profiles share the interface but retain their
  own response. Unsupported shadow-detail or film-curve handles remain disabled.
- Preserve the distinct rendered-input tone setting in Fine-Tune until its
  behavior is explicitly replaced; it is not a generic film-strength control.

### Film Color

- Display seven named families: red, orange, yellow, green, cyan, blue and
  magenta. The expanded map uses angle for hue and radial distance for chroma.
  The stock reference and edited position are distinct markers, with labels and
  numeric hue/intensity/depth inputs. Selecting a family exposes response range.
- An image picker selects the closest color family and indicates its range; it
  is not an object mask or a promise that only the clicked object changes. A
  near-neutral or unreliable sample reports that no family was selected.
- Palette cohesion brings neighboring colors closer within a family without
  simply reducing all saturation. Vivid-color restraint compresses high chroma
  more than low chroma. Both are proposed controls: define and validate an
  implementation and its interaction with existing compression before enabling.
- The map must avoid discontinuities at hue wrap, uncontrolled neutral shifts,
  and folded mappings or abrupt transitions at extreme drags. Show constrained
  edits honestly and provide per-family reset and before/after comparison.

### Crossover

- Compact shadow, midtone and highlight swatches represent the authored neutral
  response plus user adjustment; show a separate stock reference. These are not
  claims of measured stock behavior. If an accurate reference cannot be derived,
  label the visualization as illustrative or keep it unavailable.
- Expanded **Neutral** mode edits direction and intensity at three exposure
  anchors. Expanded **Color families** mode selects a palette family and edits
  hue, intensity and depth at shadow, midtone and highlight anchors. Transition
  smoothly across exposure and between neighboring hues; no hard tonal boundary.
- Neutral crossover and family response are different edits. A green shadow
  bias is not a green-foliage saturation change. Keep stock values and user
  offsets separate; the picker does not create a semantic mask. The present
  crossover and local exposure machinery do not implement this full model.

### Grain And Light

- Grain controls are model, amount, size, character, color variation and tonal
  response, plus stock default and individual reset. Provide a neutral texture
  sample and an actual-image zoom crop. Grain preview and export must use the
  same model, size interpretation, seed and image geometry.
- Halation controls are amount, spread, red-to-amber color, intensity and
  highlight response. Bloom has separate amount, spread and softness controls.
  Their behavior must be demonstrated on bright sources and ordinary colored
  surfaces; color alone must not promote an object into a glowing source.
- Current desktop controls include grain strength/size/roughness and halation
  strength/threshold/saturation/color and bloom amount. The proposed grain
  selector, additional tonal controls and spread/softness controls are disabled
  or absent until their actual backend is integrated and reviewed. Do not expose
  the correlated-grain switch as though it were already a stock calibration.

### Finish And Fine-Tune

- Finish offers direct output or an available print stock, print strength,
  contrast, paper black and color-head balance. Output brightness refers to the
  same edit as in Exposure. Scan-inspired finishes remain future work until a
  defined implementation exists.
- Preserve white balance, crop and rotation, detail, HSL and color grading.
  Any two views of one edit share a single value and history entry; the existing
  HSL mixer and the proposed film palette are separate stages, not aliases.
- For monochrome stocks, use a color-to-tone map instead of the film-color map,
  while retaining optional monochrome toning in Finish. Color-to-tone mapping
  must act before monochrome conversion; disable it until that path exists.

## Edit Contract And Migration

Future implementation adds a versioned per-photo edit representation containing
the stock identifier, retained legacy controls and stock-relative palette and
crossover overrides. Store offsets rather than absolute stock coordinates; a
zero offset means the active stock's authored response. A stock switch reapplies
the same offsets to the new stock and preserves other photo adjustments. Switching
to monochrome retains dormant color edits without applying them; switching back
restores them. No-film mode likewise keeps film-specific edits dormant.

**Contract scaffold:** `desktop/src/FilmCharacterEdit.h` and `.cpp` define a
research-stage version 1 payload: `palette` holds named family offsets and
`crossover` holds neutral and per-family exposure-anchor offsets. Missing
fields are neutral, recognized offsets must be finite numbers, and unknown
fields are retained by the payload. The validator rejects unsupported versions
and malformed known fields. Version 1 has no established units and remains inert;
version 2 has the explicitly bounded interpretation below. Qt's existing
[QJsonObject](https://doc.qt.io/qt-6/qjsonobject.html) is reused rather than a
custom serialization library; Qt notes that QVariant conversion is not always
lossless, so use JSON-compatible values and test actual round trips.

The desktop controller carries `film_character` data, preserves unknown control
keys, validates explicit edits, and reports unsupported versions through its
status. Version 1 remains inert; version 2 is consumed by the experimental
developed-input renderer path described below.
Catalog tests cover a nested store/history round trip; an offscreen UI test covers
stock switching, undo, saved-look application, copy/paste and photo reopening.
This does not establish rendering or export support. The existing copy/paste UI
regression test reported inconsistent destination crop coordinates in two runs;
the destination catalog retained the crop, and a separate test with a settled
image passed, but the original race remains unresolved and blocks a release
claim. Unsupported version loading and status visibility also need a
seeded-catalog end-to-end test. A look or preset cannot replace an unsupported
character payload without an explicit reset. A readiness fix now clears the
previous image's ready flag when a new photo is requested and suppresses a stale
preview-ready signal while a newer open is queued. The previously failing
copy/paste crop test passed after this change; additional queued-open and
unsupported-version checks are still required.

**Color backend research:** The current renderer already provides V2 local
exposure zones, hue-family compression and a stock crossover stage, but the
version-1 character payload has no finalized units, ranges or rendering order.
OpenColorIO's [grading hue curves](https://opencolorio.readthedocs.io/en/v2.6.0/guides/authoring/transforms.html)
provide established one-dimensional hue and luminance curves; Blackmagic's
[color warper](https://documents.blackmagicdesign.com/UserManuals/DaVinci-Resolve-20-Colorist-Guide.pdf?_v=1757574010000#page=139)
illustrates a two-dimensional color mesh and warns about extreme warps. Neither
has been shown to be a drop-in hue-by-exposure implementation for FilmLab's
existing native rendering path. The native application does not currently link
OpenColorIO. Do not silently reinterpret stored payload fields as existing
HSL or grading controls. Evaluate integration, performance, licensing and
preview/export behavior before choosing a backend; a novel solver requires
explicit review.

**Reuse candidate:** `cpp_engine/src/film_character.cpp` already implements a
research-only `CharacterProfile` with three exposure zones and twelve periodic
hue nodes, hue shifts in degrees, chroma gains, lightness offsets in EV, and
neutral casts. Its authored evaluator and scene tests are a stronger reuse
candidate than a new solver. It expects scene-linear ProPhoto/D50 and derives
features from its own input; desktop rendering uses developed linear-sRGB and
an exposure proxy from the earlier input. A safe integration needs explicit color
conversion, an API separating the transformed pixel from the exposure-analysis
sample, a reviewed mapping of the seven UI families to twelve nodes, and a
versioned interpretation of the previously unbounded stored payload. Reusing
the evaluator must not silently reinterpret existing edits or apply exposure
twice. The native scene tests now check equivalent perceptual coordinates across
working spaces and demonstrate that passing sRGB as ProPhoto changes hue. This
is a prerequisite check, not desktop integration or photographic validation.

**Adapter implementation:** the research evaluator now accepts an
explicit local exposure coordinate for zone selection without re-exposing the
pixel. A reference single-sample adapter converts developed linear-sRGB through
the existing ProPhoto/D50 transform, runs the authored evaluator, and converts
back without display clipping. Identity is an exact bypass, including signed and
above-one values. Native tests check explicit versus derived exposure, distinct
zone responses, no double exposure, invalid coordinates and color conversion.
The image-level path compiles the profile once, uses the V2 exposure proxy, and
is shared by desktop preview and export. Empty version-2 data is an exact pixel
bypass; version 1 is not interpreted. No stock defaults change. The sample API
still compiles per call and is not the production image loop.

Version 2 stores hue in degrees (-30..30), chroma as an additive gain offset
(-1..1), depth in neutral-equivalent EV (-1..1), and neutral a/b as Oklab
cast-per-lightness offsets (-0.05..0.05, combined radius <= 0.05). Base and
zone offsets are added, then the compiled profile validates combined limits.
The seven authored family centers (29, 55, 105, 145, 200, 260, 330 degrees)
are mapped to the existing twelve hue nodes with its normalized periodic cosine
kernel. These centers and limits are authored UI conventions, not measured film
data. No new spatial or scene-statistics steering is introduced.

Controlled same-size synthetic preview/export tests pass and a zero edit is
pixel-identical. Diagnostic Superia-based portrait, beach and garden previews
show visible effects, including warmer portrait skin. Warm or orange skin is not
automatically a defect: skin is rendered by the same hue/chroma/exposure response
as any other subject, and the appropriate direction and strength depend on the
stock and photographic reference. This diagnostic setting is not a stock
calibration. A full portrait export
compared with the fit preview after AREA reduction had mean absolute encoded
channel difference 3.68/255 and p95 16/255. This does not establish preview/
export parity. The same no-edit control measures 3.41/255 and p95 14/255;
comparing the edit's preview delta with its resized JPEG export delta gives
1.28/255 mean and p95 6/255. JPEG encoding and nonlinear resolution-dependent
processing are possible contributors, not established causes. A focused image
test verifies identical RGB and exposure receive the same result when unrelated
image content changes. The visual controls, full-resolution compatibility review,
unsupported-version load test and broader photographic acceptance remain open.

#### Preview/export investigation, 1 December 2026

The previous comparison used the look-proxy preview, not an interactive UI
capture. Its source is the draft RAW decode reduced to 1024 pixels; export uses
a separate full RAW decode and a 2048-pixel analysis proxy. The preview applies
nonlinear rendering after reduction, while export renders before reduction. The
new character stage also receives exposure proxies at those different scales.
Thus the paths cannot be assumed equivalent, even with identical controls.

A guarded decode-only comparison of the same portrait measured mean absolute
linear RGB differences of 0.00188, 0.00129 and 0.00105 after area reduction to
683 x 1024, with much smaller signed means. Differences therefore already exist
before the film stage, but this is not an attribution of the finished mismatch.
In the existing no-edit comparison the preview-minus-export mean in encoded
RGB is approximately [1.44, 6.90, 1.34]/255, and smooth areas differ more than
high-gradient areas (4.61 vs 3.46/255 absolute). The new edit changes the
comparison further; it is not the original cause. The output comparison includes
JPEG compression and display-encoded resizing, so it is not a linear-stage test.

Subsequent isolation identified a concrete pipeline mismatch: the preview calls
`apply_dye_contamination` after tone response, but the export path does not call
it. With the stock disabled, the same portrait's preview/export difference is
0.80/255 mean and its green-channel signed difference is 0.40/255. With Superia,
stage comparisons remain close through tone (1.20/255 mean absolute), then
diverge at dye/color response (3.18/255; green signed difference 5.86/255).
Applying Superia's configured dye coefficients to the encoded preview tone
stage, approximately decoded to linear and re-encoded, predicts a green change
of 6.98/255. This supports the missing dye stage as the main cause of the
observed green offset; it does not establish exact parity after repair. The
stage crops are JPEG diagnostics, not floating-point attribution.

The missing stage affects every export whose stock has nonzero dye contamination,
not just Superia or V2 character edits. Restoring it will alter existing exports
and needs regression checks for color and monochrome stocks, preview/export at
matched size and real-photo fit view, and preservation of controls and saved edits.
The export now runs the existing dye stage immediately after tone, matching the
preview. A same-size Superia regression failed before the change (1.82/255 mean)
and passes afterward (0.51/255); reversal and monochrome controls also pass.
For the original portrait, the no-edit full JPEG export versus fit proxy dropped
from 3.41/255 mean and p95 14 to 0.83/255 and p95 3; the mean green offset
fell from 6.90/255 to 0.10/255. This does not establish universal parity across
all images, zoom levels or effects. Existing saved edits are unchanged, but new
exports of affected stocks will differ from older exports and match their preview
more closely. Decode measurements are in
`test-outputs/character-decode-diagnosis-1201/report.json` while retained; stage
images are in `test-outputs/character-stage-parity-1201/`.

Persist the complete versioned edit through catalog records, history, presets,
copy/paste and export; group and per-control reset must agree with that model.
The current desktop stores sparse controls merged with defaults, and preset import
ignores unknown keys: migration must extend those paths rather than relying on
the current flat map to preserve new structured fields. Unknown future data must
not be silently dropped when an edit is saved; reject unsupported versions or
preserve opaque data with a visible warning.

Existing edits automatically adopt approved upgraded rendering on release and
may change appearance. Preserve existing saved adjustment intent and document
the visual compatibility impact before release. Do not claim pixel-identical
old renders or silently convert controls to unrelated new semantics. Existing
values without a validated equivalent remain active as legacy controls and are
available to inspect/reset; migration records the original values.

### Existing Control Mapping

| Existing control or group | Planned location and migration |
| --- | --- |
| `profile_strength` | Retain as legacy film tone strength; not equivalent to proposed overall Film Strength. |
| `exposure_placement`, `film_exposure_ev` | Exposure scene placement and film exposure. |
| `adaptive` | Preserve the current setting and effect; audit its consumer and expose it only with an accurate description. Do not fold it into scene placement silently. |
| `exposure` | Output brightness, one shared value in Exposure/Finish. |
| `film_contrast`, `highlight_rolloff`, `shadow_lift`, `rendered_input` | Retain their existing film-tone meanings; map to new handles only where behavior is verified equivalent. |
| `contrast`, `highlights`, `shadows`, `whites`, `blacks`, `midtones` | Preserve existing output-grade controls in Fine-Tune; do not silently substitute film-curve edits. |
| `film_color_density`, `emulsion_color_density` | Preserve as legacy film color adjustments; neither automatically becomes palette cohesion. |
| `highlight_color_hold`, `shadow_color_retention` | Preserve existing color-retention semantics; expose alongside new controls only if their stage and interaction are clear. |
| `crossover` | Preserve legacy stock crossover strength; do not convert to three anchor offsets without a verified equivalent. |
| `cg_crossbalance`, `cg_*` | Preserve manual split toning and color grading as output-grade adjustments, not neutral stock crossover. |
| `hsl_*` | Preserve the existing eight-band output mixer; proposed seven-family film map is separate. |
| `temp`, `tint`, `saturation`, `vibrance` | Preserve white balance and global color controls in Fine-Tune. |
| `grain_auto`, `grain_strength`, `grain_size`, `grain_roughness` | Preserve existing auto/manual values and sentinel behavior until model migration is explicitly validated. |
| `halation_strength`, `halation_threshold`, `halation_saturation`, `halation_color`, `bloom` | Preserve current controls and meanings; do not invent a mapping to future spread/softness. |
| `print_stock`, `print_strength`, `print_c`, `print_m`, `print_y`, `print_contrast`, `print_black_point` | Preserve as Finish print controls. |
| `texture`, `clarity`, `dehaze`, `sharpness`, `sharpness_mask`, geometry controls | Preserve detail and geometry behavior and saved values. |

## Worked Examples

- **Superia 400:** Start from the authored stock, select Crossover > Neutral and
  add a restrained green shadow offset; separately adjust red-family intensity
  over exposure. Check whether skin becomes unacceptably green or ruddy. The
  existing research candidate is illustrative, not a shipping or measured match.
- **Astia 100F reversal:** Adjust the highlight roll-off and midtone contrast
  on the stock's own response, then alter a pink-family palette point. Do not
  apply a negative-film shoulder or assume soft color means gray or crushed.
- **HP5 Plus monochrome:** Select the color-to-tone map and lighten the red
  family relative to blue before conversion, then choose grain and paper black.
  This map is proposed, not presently established as a desktop capability.
- **Portrait:** Sample a cheek, confirm orange/red range selection, and adjust
  intensity while monitoring its crossover through shadows and highlights.
  The same colors elsewhere also change; no automatic skin mask is implied.

## Delivery Gates

1. Specify and implement the shared edit contract, persistence and compatibility;
   audit legacy controls and prevent silent data loss.
2. Implement and separately validate tone, palette and exposure-dependent
   crossover backend behavior, using stock parameters and explicit user offsets.
   Research established techniques and review any proposed novel solver first.
3. Build compact and expanded visual controls only for working backend features;
   include keyboard/numeric interaction, accessibility and history behavior.
4. Integrate and review grain and light features independently of color work.
5. Review the complete panel and publish the saved-edit appearance change before
   release. Use the guarded research runner and existing artifact budgets.

Acceptance requires stock-switching, dormant-edit restoration, old-edit migration,
catalog/preset/copy-paste/export round trips, reset and undo/redo tests. Exercise
missing/invalid data, unsupported features, keyboard and assistive technology.
Check neutral ramps, hue wrap, extreme map drags, continuity and stable response
when unrelated image content changes. Inspect varied portraits and complexions,
foliage, skies, saturated colors, difficult shadows and bright sources across
exposure. Compare preview and export at fit and zoom. Numerical passes protect
correctness; photographic review decides whether the look works. Do not release
unverified controls or describe the open preview/export issue as resolved.
