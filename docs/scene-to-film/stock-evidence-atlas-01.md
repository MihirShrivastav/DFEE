# Stock Evidence Atlas 01

2026-11-26. Documentation milestone F1B, evidence slice. No renderer or profile
changes. This is a research inventory, not a stock calibration certificate.

Companion documents: [behavior specification](film-behavior-spec-01.md) and
[evaluation protocol](film-behavior-evaluation-01.md).

## Reading The Evidence

The existing 33 YAML profiles identify products and contain authored rendering
controls. Their presence does not establish measured material parameters. Product
names also do not identify coating generation, format, processing or scanner.

Evidence labels used throughout this dossier:

| Label | Meaning | Does not establish |
| --- | --- | --- |
| Measured | A measurement or published curve, with its conditions and provenance retained | That it measures our camera, roll, scanner or separate dye concentrations |
| Manufacturer-described | A product specification or qualitative statement | Numerical coefficients for an emulation |
| Derived | A calculation from declared inputs/assumptions | More information than those inputs contain |
| Authored | A deliberate approximation, diagnostic control or creative choice | Measured stock chemistry |
| Unknown | Not established by reviewed evidence | Permission to substitute a plausible-looking default |

Published representative curves are measured evidence in this taxonomy, not
independent project measurements. A transcribed curve is derived and adds digitizing
error. Keep evidence labels per parameter, not just one confidence label per stock.
Separate a source's publication date from retrieval date and website upload date.

## Source Register And Reuse Decision

Sources reviewed online on 2026-11-26; no source PDF, implementation checkout or
dependency environment was added to the repository for this dossier.

| ID | Primary source / version | Supported use and limit |
| --- | --- | --- |
| K19 | [Kodak H-1-5219, March 2026](https://www.kodak.com/content/products-brochures/motion-picture/KODAK-VISION3-5219-7219-technical-information.pdf), [manufacturer-hosted mirror](https://kodakcraftprodcontent.z13.web.core.windows.net/content/products-brochures/motion-picture/KODAK-VISION3-5219-7219-technical-information.pdf) | Process, illumination, current construction and representative curves. Canonical endpoint timed out during this audit; identical-titled/date document was readable at the manufacturer mirror. Not an off-neutral coupling calibration. |
| K07 | [Kodak H-1-5207 technical information](https://www.kodak.com/content/products-brochures/motion-picture/KODAK-VISION3-250D-5207-7207-technical-information.pdf) | Daylight cinema-negative/process reference. Search-indexed source located; full generation/curve audit remains open. Do not transfer K19 construction by family name. |
| C8 | [CineStill 800T exposure guidance, updated 2022-11-02](https://help.cinestillfilm.com/hc/en-us/articles/360028874632-How-do-I-rate-CineStill-800Tungsten) | Intended exposure/process relationship; qualitative latitude and grain observations. Not complete sensitometry. |
| CF | [CineStill FAQ](https://cinestillfilm.com/pages/frequently-asked-questions) | Manufacturer discussion of processing and anti-halation. Product-specific claims need matching generation; this living page is not a pinned material dataset. |
| CP | [CineStill film-family primer](https://print.cinestill.film/blogs/news/cinestill-film-stock-primer) | Product-family/daylight context for 50D and 400D. Descriptive source located, not a curve audit or proof of an identical donor stock. |
| P4 | [Kodak E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf) | Portra 400 representative characteristic/sensitivity data and stated process. Existing transcription has a source hash. |
| E1 | [Kodak E-4000, August 2018](https://www.kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4000_ektachrome_100.pdf) | E100 process, neutrality, characteristic and normalized dye data. Not interchangeable with Portra's density records. |
| KG | [Kodak Essential Reference Guide for Filmmakers](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf) | Background on film structure, sensitometry, exposure and workflows. Not stock-specific interaction coefficients. |
| FV | [Fujifilm Velvia 50 bulletin AF3-0221E2](https://asset.fujifilm.com/master/emea/files/2020-10/a71dda63e2662f012b3b74110794918a/films_velvia-50_datasheet_01.pdf) | Official curve source located; not digitized or qualified here. URL date is not proof of coating date. |
| ID | [Ilford DELTA 3200 F25](https://www.ilfordphoto.com/wp/wp-content/uploads/2025/07/DP3200_F25.pdf), [technical index](https://www.ilfordphoto.com/technical-data/) | Distinguishes measured speed from intended EI/development. Index is a research entry point, not evidence that every Ilford curve was audited. |
| SC | [spektrafilm couplers at 3bb2c2d2801ff68b92019cf1dbcbb133d60832bc](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/model/couplers.py) | Maintained implementation precedent for interaction modeling and neutral-curve compensation. Its assumptions are not manufacturer measurements. |

Reuse published evidence and established evaluation concepts first. No code/data
adoption is approved here. Retain the dependency/asset-rights review in
[roadmap 01](emulation-roadmap-01.md); do not copy external coefficients or datasets
under an assumption that reading source grants redistribution rights. No novel
solver is authorized. An unavailable source leaves an explicit gap, not a fitted
replacement based on a favorite photograph.

## Anchor A: CineStill 800T And VISION3 500T

### Facts And Important Distinctions

K19 describes 5219 as tungsten-balanced at 3200 K, EI 500, for ECN-2. Its March
2026 construction uses an anti-halation undercoat in place of traditional remjet.
The generation must therefore be identified before choosing a transport model.
These are manufacturer-described facts; the extent of return suppression remains
unmeasured here. Do not infer that remjet-free means anti-halation-free. [K19]

C8 recommends EI 800 under tungsten with C-41 and relates 800T's origin to 5219.
It describes a process-related change in speed/contrast. This does not establish
that every current product shares an identical coating, or supply a numerical
ECN-2-to-C-41 transform. Its exposure/grain observations are qualitative checks,
not parameters transferable into our decoder-relative exposure scale. [C8]

Neither product's name establishes a teal-orange palette. Strong appearance can
come from illumination mismatch, saturated sources, processing, transport and
readout. These explanations must be distinguished rather than combined into a
single stock-strength slider. This is our derived modeling requirement, not a
claim that the products have no distinctive color behavior.

### Comparison Design

| Axis | Controlled comparison | Interpretation / missing evidence |
| --- | --- | --- |
| Product | 800T versus named 5219 generation | Related origins do not prove identical current layer parameters. |
| Processing | C-41 versus ECN-2 as separate process identities | Need process-specific response data; changing a gamma knob is only an authored approximation. |
| Illumination | Declared tungsten, daylight and mixed-source hypotheses | As-shot WB does not recover original spectra or guarantee an invertible lighting correction. |
| Exposure | Same effective-band exposure sweep, then separately declared EI placement | Do not conflate rating difference with intrinsic sensitivity or scanner lift. |
| Development | Compare neutral curves and off-neutral response separately | Neutral curves cannot identify arbitrary hue displacement or interimage strength. |
| Transport | Historical remjet, current undercoat, or unknown construction | No transfer of halo radius/return fractions without evidence. |
| Readout | Fixed negative interpretation, then separate print/creative readout | Scanner balance must not masquerade as the material's native cast. |

### Expected Questions, Not Predetermined Answers

Track whether reds, cyans, greens and skin-like colors follow different exposure
trajectories; whether near-white color separation survives; and whether a cast
comes from neutral-axis drift or just a few saturated sources. Expect no fixed
direction or magnitude until measured or explicitly authored. A night image's
colored lamps are useful stress cases, not stock calibration targets.

Halation belongs to the earlier exposure-transport design, not this local color
model. Later tests must isolate it from bloom and record whether a bright source
is observed or highlight-estimated. A strong red halo is not a reason to increase
all red/orange surface responses. Missing source intensity remains unknown.

### Existing Profile Assumptions To Audit

These values are implementation evidence only; profiles remain unchanged.

| Profile / field | Observed authored setting | Decision |
| --- | --- | --- |
| `vision3_500t`, crossover comment | Describes a classic teal-orange crossover | Unsupported as an intrinsic universal stock property by this source review. Do not inherit as measured evidence. |
| `vision3_500t`, shadow/highlight a,b | (-0.10,-0.32) / (0.18,0.26) | Authored opponent-color offsets, not layer sensitivities or density records. |
| `cinestill_800t`, shadow/highlight a,b | (-0.07,-0.20) / (0.15,0.22) | Likewise authored; restrained wording does not validate the numbers. |
| `vision3_500t` / `cinestill_800t`, crosstalk | 0.24 / 0.32 | Not identified chemical coupling coefficients. |
| Both, characteristic-curve parameters | Normalized renderer controls including d_max 0.985 | Not optical-density calibration or proof of a measured film exposure range. |
| Both, halation defaults | Existing authored spatial controls | Not a measured generation-specific return model. No changes in this dossier. |

## Anchor B: Portra 400 And Ektachrome E100

P4 specifies a daylight/flash color negative and supplies C-41/Status M neutral
characteristic records. Its minimum/midscale spectral-density traces are not three
isolated dye spectra. The prototype transcription is derived from these data,
not new measurements. P4 also identifies image-modifier/DIR chemistry, supporting
investigation of interactions without determining their coefficients. [P4]

E1 describes daylight/flash E100, E-6 processing and a neutral tone scale. Its
characteristic data use Status A. Density falls with increasing exposure for the
positive material; the negative control has the opposite direction. The
normalized dye plots are not a full exposure-dependent material calibration. [E1]

| Question | Portra negative control | E100 reversal control |
| --- | --- | --- |
| Material output | Effective negative density records with measurement convention | Effective positive density records with its own convention |
| Bright scene exposure | Higher negative density over the supported rising range | Lower positive density over the supported falling range |
| Photographic interpretation | Requires scan inversion/interpretation or a print stage | Transmission through the developed positive under declared viewing light |
| Color compression | Inspect development separately from inversion/print/view effects | Inspect development separately from transmission/view effects |
| Neutrality | Preserve the measured reference locus, then declare readout balancing | Do not impose a fashionable cast against the neutrality reference |
| Missing | Off-neutral exposures, calibrated mapping/readout, isolated dye basis | Audited transcription, off-neutral response, qualified transmission/readout |

Status M and A are measurement conventions, not interchangeable RGB channels.
Do not apply Beer-Lambert transport directly to arbitrary status records as if
they were spectral density. Separate layer state from effective records in the
future type contract. No promise that one universal highlight-desaturation rule
works for both materials.

## Coverage Matrix: All Current Profiles

Inventory: 33 files in `profiles/stocks`, checked 2026-11-26. This table includes
every current ID exactly once. It is NOT 33 completed literature/calibration
reviews. Process/illumination entries without a reviewed source are intended
research targets (authored classification), not newly verified specifications.
All profile coefficients remain authored unless individually traced otherwise.

Scope codes: **N** negative control; **R** reversal control; **B** monochrome
exposure/density control. These describe future scope after qualification, not
current new-path support. B excludes color casts, hue displacement and color-record
coupling; spectral sensitivity and print/toning appearance remain relevant.
Unreviewed means unknown generation and unaudited primary curves, even when the
product family is familiar.

| Stock ID | Intended process / illumination | Generation / available evidence | Specific gap and future scope |
| --- | --- | --- | --- |
| `astia_100` | E-6 / daylight target | Legacy Astia 100F identity; profile only | Historical sheet/format identity, positive curves/readout; R |
| `cinestill_400d` | C-41 / daylight | CP descriptive lead; coating unqualified | Own sensitometry; no assumed 250D equivalence; N |
| `cinestill_50d` | C-41 / daylight | CP descriptive lead; coating unqualified | Own process curves/transport; no scaled 800T parameters; N |
| `cinestill_800t` | C-41 / tungsten | C8/CF; current coating equivalence unknown | Off-neutral response, C-41 curve set, transport; N anchor |
| `colorplus_200` | C-41 / daylight target | Unreviewed; profile only | Product/region generation, curves/readout; N |
| `delta_100` | B&W developer to declare / sensitivity to audit | Ilford index located, sheet not audited | Developer/time/temperature and spectral weighting; B |
| `delta_3200` | B&W developer to declare / daylight speed reference | ID distinguishes ISO 1000 in ID-11 from EI 3200 use | Do not treat YAML base_iso 3200 as measured speed; process curves; B |
| `delta_400` | B&W developer to declare / sensitivity to audit | Unreviewed construction/format; index lead only | Process/base identity and response; B |
| `eastman_double_x` | D-96 target / illumination-dependent EI to audit | 5222 name in profile; full sheet not audited | Developer curve and spectral weighting, not a single ISO assumption; B |
| `ektachrome_100` | E-6 / daylight-flash | E1 August 2018 E100, not historical E100 variants | Transcription, off-neutral and readout qualification; R anchor |
| `ektar_100` | C-41 / daylight target | Unreviewed; profile only | Sensitivity, color-separation evidence, process/readout; N |
| `fp4_plus_125` | B&W developer to declare / sensitivity to audit | Ilford index lead; sheet not audited | Process-specific curve/sensitivity; B |
| `fujicolor_c200` | C-41 / daylight target | Historical C200 name; unreviewed | Do not substitute current Fujicolor 200 by name; N |
| `fuji_eterna_250d` | ECN-2 target / daylight target | Historical cinema identity; code/generation unknown | Exact stock code, archival curves and process; N |
| `gold_200` | C-41 / daylight target | Unreviewed; profile only | Generation/format, curves and off-neutral response; N |
| `hp5_plus` | B&W developer to declare / sensitivity to audit | Ilford index lead; sheet not audited | Process-specific curve/sensitivity; B |
| `kodachrome_64` | Late-generation K-14 / daylight KR target, PKR separately identified | June 2009 E-88/E-55 source/profile audit in [review 01](kodachrome64-review-01.md); plots not transcribed/qualified | Independent authored reversal tone/color targets proposed; not an E-6 or Portra parameter variant; no new-path stock rendering yet |
| `neopan_acros_100` | B&W developer to declare / sensitivity to audit | Original/II identity unresolved | Choose generation; no silent ACROS II substitution; B |
| `pan_f_plus_50` | B&W developer to declare / sensitivity to audit | Ilford index lead; sheet not audited | Process-specific curve/sensitivity; B |
| `portra_160` | C-41 / daylight target | Unreviewed generation; profile only | Own curves, not a rescaled Portra 400; N |
| `portra_400` | C-41 / daylight-flash | P4 January 2025; existing hashed transcription | Off-neutral data, mapping/dye/readout gaps; N anchor |
| `portra_800` | C-41 / daylight target | Unreviewed generation; profile only | Own curves/sensitivity; no ISO-scaled Portra 400; N |
| `provia_100f` | E-6 / daylight target | Unreviewed; profile only | Product/format, positive curves and readout; R |
| `pro_400h` | C-41 / daylight target | Historical identity; unreviewed | Layer architecture, curves, off-neutral evidence; N |
| `superia_400` | C-41 / daylight target | Exact Superia variant unresolved | Product/region/generation required before fitting; N |
| `tmax_100` | B&W developer to declare / sensitivity to audit | Unreviewed; profile only | Process-specific curve/sensitivity; B |
| `tmax_400` | B&W developer to declare / sensitivity to audit | Generation unreviewed; profile only | Process-specific curve/sensitivity; B |
| `tri_x_400` | B&W developer to declare / sensitivity to audit | 400 target; exact stock code to audit | No Tri-X reversal substitution; process curves; B |
| `ultramax_400` | C-41 / daylight target | Unreviewed; profile only | Generation, curves and off-neutral evidence; N |
| `velvia_100` | E-6 / daylight target | Unreviewed; profile only | Distinguish Velvia 100 from 100F; own curves; R |
| `velvia_50` | E-6 / daylight target | FV official source located, not digitized | Format/generation and positive material/readout; R |
| `vision3_250d` | ECN-2 / daylight | K07 lead; construction audit pending | Own curve/transmission data; no inherited K19 generation; N |
| `vision3_500t` | ECN-2 / tungsten | K19 March 2026 undercoat; historical variant separate | Versioned construction, off-neutral data and readout; N anchor |

## Feature Availability And Missing Evidence

| Requirement | What we have | What remains missing / rule |
| --- | --- | --- |
| Stable technical pixels | Qualified scoped `SceneInput`, signed ProPhoto/D50 and provenance | Not absolute film exposure or cross-camera radiometry |
| Exposure scale | Decoder-relative values, signed-Y counts, positive-Y EV summary | Explicit camera-to-film normalization; no median placement |
| Effective-band mapping | Existing controls and rejected/parked experiment history | Reviewed forward mapping and signed-domain policy |
| Color trajectories | Old hue/chroma and exposure-hue-chroma occupancy | New-input qualification, hue validity/tails; no hidden stock adaptation |
| Local context | Old bright-region/texture descriptions | Scale/reliability qualification; not emitter or material identification |
| Illumination | Technical WB/context and capture metadata | Incident spectrum, per-source illumination and metameric identity |
| Highlight validity | Ceiling/plateau counts and explicitly estimated CFA changes | Aligned uncertainty/support maps; no recovered brightness claim |
| Material | Portra effective neutral records; E100 primary evidence | Process/versioned off-neutral behavior, readout and dye basis |
| Interaction | Manufacturer chemistry descriptions and SC precedent | Identifiable coefficients or explicit authored bounds |

## Audit Verdict And Next Gate

Accept this as the evidence inventory, not as material-model acceptance. Primary
evidence supports separating exposure, material, process, transport and readout.
It does not justify declaring either tungsten stock an intrinsically extreme
teal-orange transform or identifying arbitrary hue shifts from neutral curves.

Prioritize Portra/E100 controls and explicitly uncertain CineStill/5219 comparisons.
Record unresolved product generations rather than collecting unlimited example
images. Do not delay core contracts until all 33 stocks are calibrated. The next
slice defines candidate behaviors and controlled evaluation, not renderer code.
