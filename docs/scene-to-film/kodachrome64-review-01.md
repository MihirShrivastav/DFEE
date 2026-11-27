# Kodachrome 64: Evidence, Profile Audit And Roadmap

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: research/design for review; no new Kodachrome rendering or coefficient change.
Preceding gate: [combined spatial review 23](implementation-23.md).

Follow-up: this roadmap was approved. [Implementation 24](implementation-24.md)
delivers K64-A/B as explicitly authored tone goals and a fresh tone-only candidate,
with a retained/hash-checked E-88 source and three-photo review. Published density
curves were inspected, not numerically digitized. K64-C/D remain open; this audit's
original no-change status describes the audit, not the subsequent implementation.

The [full character guide](kodachrome64-color-character-guide.md) and
[first color-authoring design](kodachrome64-color-design-v1.md), added 2026-11-28,
expand K64-C into per-color photographic goals and independent effective-response
targets. They do not constitute implemented color coefficients or measured stock
calibration; preserve the tone-only control for the next comparison.

[Implementation 25](implementation-25.md) now delivers K64-C's independent local
color candidate and scoped atlas/six-photo bracket review. Final composite stock
acceptance, independent K64 texture and app delivery remain held; no legacy
profile/default is silently promoted by those results.

## Target And Evidence

Propose a clean, fresh, normally processed late-generation Kodachrome 64 daylight
appearance, with an explicitly authored digital readout. Not faded/expired film,
not a universal vintage grade, not a chemistry simulator. Keep consumer KR and
professional PKR identities documented; do not silently generalize across eras.

Primary manufacturer publications, currently hosted by an archive:

- **K88:** [Kodak E-88, June 2009](https://125px.com/docs/film/kodak/e88-2009_06.pdf).
  Identifies KR as daylight/flash K-14 reversal, for transmission viewing around
  5000 K. Lists granularity 10 at density 1 with a 48-micrometre aperture/12X; advises
  against pushing 64. Describes scanner tone/gray-balance adjustment. Page 4 names
  characteristic, sensitivity, dye and MTF charts.
- **K55:** [Kodak E-55, June 2009](https://125px.com/docs/film/kodak/e55-2009_06.pdf).
  Identifies professional PKR and its reference conditions. Page 4 characteristic
  chart F002_0490AC declares daylight, 1/50 second, K-14, Status A. The 64 chart IDs
  match those in K88: these are not two independent measurements. Kodak's notice
  limits curves to representative tested product/conditions, not every roll.

These are Kodak-authored primary documents on a third-party host, not a currently
maintained official product page. Curve plots have not been numerically transcribed
or qualified here. Future retained downloads require hashes and one shared copy
under the active research build; no new environment or solver is needed.

The user-supplied `0005_A.aDil_The-Kodachrome-Project.jpg` was opened, not altered.
It offers a qualitative visual pointer: deep blacks, textured warm skin, strong
red cloth, cyan/cool-metal accents and separated dark detail. Filename alone does
not establish film/process/scanner/exposure provenance. The JPEG includes its
readout/editing; it cannot calibrate response, granularity or MTF. Do not fit all
photos to that one image or mistake sharpening/scan grain for measured film data.

## Audit Of The Existing Shipping Profile

`profiles/stocks/kodachrome_64.yaml` stays unchanged. Reuse intended identity and
research leads, not its unqualified coefficients or old pipeline assumptions.

| Existing item | Audit / new-path decision |
| --- | --- |
| `raw_baseline_strength: .82` | Explicitly compensates for an already developed RAW baseline; inapplicable to the fresh technical scene contract. Do not import. |
| Gamma 1.38, latitude 5.8, toe/shoulder numbers, Dmin .036/Dmax .985 | No per-value measured source or units in this file. Authored legacy controls, not digitized Status A density. Do not present as manufacturer measurements. |
| Universal saturation 1.20 and highlight desaturation .32 | Authored choices, not published off-neutral exposure response. Re-author independent hue/chroma/exposure coordinates. |
| Channel multipliers, Lab bias, hue/crossover coefficients | No auditable color/exposure fit. Comments do not turn these into measured chemistry. Preserve shipping behavior; start a separate new candidate. |
| Halation `specular_only`, pixel radii 2/7 | Neither source selection nor pixel radii transfer to the qualified scene-linear/mm stage. Its construction comment is a research lead, not a measured PSF/gain. |
| PGI 30, grain strength .2, size .25 | Not numerically equivalent to published rms granularity 10. Aperture/scale/readout differ. Any fresh controls must remain labeled authored and visually checked. |
| Relative comparisons with Provia/Velvia | Not a contract. Replace by targets in the shared response space; identity/other-stock comparisons may help review, not define this material. |

Manufacturer-described sharpness is not proof that we have delivered a new
acutance stage. The current character engine has no dedicated qualified detail
response. Do not fake one by increasing saturation, grain or edge halos.

## Proposed Own-Space Response Contract

Create a new `CharacterProfile` from neutral defaults, not a Portra factory copy.
Proposed identity: `authored:kodachrome64-character.v1`, offline only. Reuse existing
PCHIP tone/chroma curves, fixed exposure weights, periodic hue controls and
independent reference tests. No new solver, LUT-fitting framework or spectrum model.

Record each target with axis, coordinate range, units, evidence label, authored
value/tolerance and failure criterion. Missing measurements stay unknown. No
parameter may mean only "more/less than another film".

ISO 64 identifies the target stock; it is not a calibrated RGB gain. Do not
automatically darken the photo using camera ISO/64 or a comparison with Portra.
Keep explicit scene placement, film EV and readout EV independently owned.

| Responsibility | Feature-space targets and tests |
| --- | --- |
| Tonal body | Author explicit scene-EV neutral response around Y=.18: anchors at -8,-5,-3,-2,-1,0,+1,+2,+3,+5,+8 EV. Inspect material response and fixed-view encoded output separately. Define black separation, middle slope, toe and highlight compression before hue tuning. Numeric anchors need a reviewed target sheet, not guessed Kodak coefficients. |
| Reversal behavior | Test the authored positive appearance independently of negative/paper experiments. Published positive density is not the engine's positive scene-EV curve; no direct sign-flipped density or copied negative inversion. Preserve finite signed/HDR handling and clearly label defensive tails, not physical density limits. |
| Red / orange / yellow | Target chroma and depth separately using the existing hue nodes/exposure zones. Rich high-chroma reds must retain neighboring-red detail; low-chroma warm skin must not become uniformly orange/red. Hue/chroma reliability is available; no semantic skin detector is implied. |
| Yellow-green / green | Specify foliage separation, shadow depth and high-chroma compression independently. No blanket green suppression or teal-shadow preset as a film fact. |
| Cyan / blue | Define hue trajectories, chroma and lightness/depth across exposure, preserving cyan/blue separation and sky gradients. Do not globally recolor blues to match one reference JPEG. |
| Magenta / violet | Include saturated flowers/fabrics and hue-wrap controls so a warm palette does not turn valid colors into muddy reds or clipped purple. |
| Color compression | Use fixed relative-chroma sweeps .00,.03,.08,.16,.30,.60 and neighboring-color pairs. Deepen color without collapsing neighboring hues or bleaching the whole image. Inspect compression before and after the sole viewing transform. |
| Neutral axis / casts | Begin with declared neutral-reference behavior; any exposure-dependent departure requires its own authored target. Do not assume compulsory teal shadows/orange highlights, aging or processing drift. |
| Texture / glow | Independently scoped stock controls after tone/color acceptance. No import of Portra texture or the spatial test's warm-return gain as a K64 default. Keep source identity and full-frame scale contracts. |

Use the engine's actual twelve periodic hue nodes and fixed exposure-zone basis;
map color names to controlled swatches/coordinates in the atlas rather than
assuming equally spaced named colors. Bind local features once from the exposed
input, following the existing contract. Histograms remain diagnostics, not silent
per-photo stock retuning. Camera WB does not recover film illumination spectra.

## Implementation Roadmap For Review

1. **K64-A, targets first:** retain/hash the scoped primary source; independently
   inspect/transcribe the 64 characteristic plot with uncertainty if using numeric
   guidance. Freeze authored neutral/contrast/roll-off goals under the existing
   view, with gray and exposure sweeps. No photo-specific exposure fitting.
2. **K64-B, fresh tone candidate:** independent native profile builder plus Python
   reference/continuity/black/tail tests. Hold palette identity initially; inspect
   toe, middle body, highlight separation and composite viewing. Reuse PCHIP.
3. **K64-C, color character:** author hue/chroma/depth/compression/cast coordinates
   from the atlas and qualified data, with explicit measured/derived/authored
   labels. Test colored exposure sweeps, hue wrap, near-neutral skin, neighboring
   colors, signed/HDR and uncertain highlights. Do not hide camera/view failures.
4. **K64-D, photographs and texture:** daylight landscape/foliage, skin, saturated
   fabric/flowers, chrome and an artificial-light stress case at fixed -1/0/+1 EV.
   Use several existing RAWs, including an unseen supported subject. Review local
   response first, then independently chosen grain/spatial settings; camera/input
   failures stay explicit. Deliver accept/revise/hold, not automatic app promotion.

Shared engine capabilities can implement the initial local response. Acutance,
explicit film-balance behavior and final zoom/export parity remain genuine gaps;
scope them separately if this stock exposes a need. Rejected shortcuts: renaming
Portra, copying legacy compensation, universal vintage casts, inventing measured
values from a JPEG, applying film curves twice or rebuilding parked spectral work.

No Kodachrome code/default/source-photo changed in this audit. Next implementation
gate is review of this roadmap and the independent tonal targets, not approval of
the legacy coefficient set. Startup for the unchanged current engine is documented
in Implementation 23; no new stock CLI or endpoint exists yet.
