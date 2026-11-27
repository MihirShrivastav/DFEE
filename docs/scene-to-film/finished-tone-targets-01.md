# Finished Tone Targets 01

Date: 2026-11-27. Status: **authored target and reference feasibility delivered;
native implementation and photographic review proposed, not app promotion**.

## Goal And Ownership

Produce a finished Portra-inspired photographic tonal response: readable lower
midtones, substantial shadows, a clear but not brittle middle, and graceful bright
tones without washing out the whole image. This is a look-design target, not a
claim of measured Portra curves or a chemical simulation. Keep camera conversion,
palette/depth settings, input placement and display reference fixed during review.

This follows [implementation 18](implementation-18.md), whose late exposure/depth
ablation did not justify universal brightening or removing color depth. It does
not reopen that parameter sweep. The [engine checklist](engine-build-status-01.md)
still owns acutance, grain, halation and the remaining delivery gaps.

## Research And Reuse

Rechecked primary sources:

- [Kodak Portra 800 E-4040, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf)
  describes balanced color, skin reproduction and useful shadow/highlight detail.
  Its density/characteristic curves do not specify our finished display luminance.
  Numeric targets below are authored, not extracted sensitometry or scan matching.
- [ACES tone mapping](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/)
  includes a complete display tone response. Keep the pinned ACES 2.0 100-nit view
  as the only display renderer; do not stack a second complete display transform
  or invert ACES to fit photographs.
- [SciPy PCHIP](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
  provides established shape-preserving interpolation with continuous first
  derivatives. Reuse the existing native evaluator/reference, including its explicit
  unit endpoint slopes and linear tails; no custom solver or new curve family.
  Local pinned SciPy is 1.17.1; the live manual is newer. No dependency upgrade is
  needed or implied by checking the established method.

Alternatives considered: a late global EV lift is cheap but pales several photos;
more midtone contrast deepens already-dark lower mids; removing all depth loses
intentional color body; OCIO grading adds another ownership question. A different
manually authored response in the existing PCHIP is the smallest testable option.

## Coordinate Contract

Input is a neutral linear ProPhoto/D50 triplet `.18 * 2^e`, after explicit input
placement. It is a normalized test coordinate, not a claim that a camera's RAW gray
card is calibrated to .18. Output Y is independently measured display-linear D65
luminance relative to white, after the pinned ACES view. It is not encoded sRGB,
ACES J, film density or an image histogram percentile.

The machine-readable [proposed target](finished-tone-target-v1.proposed.json) binds
the config/display/view. Readout and view EV are both zero. This target describes
the **tone-only neutral response**; palette/cast effects and colored highlight
behavior require separate native/photo checks. A neutral-target pass is not a
finished film-look acceptance.

## Authored Targets And Current Findings

All ranges below are authored design goals, not manufacturer measurements. They
were declared before evaluating the proposed response; do not relax them to pass
a rejected candidate. They remain reviewable design decisions, not immutable facts.

| Input EV | Desired viewed Y | Existing standard | Reference proposal | Purpose |
| ---: | --- | ---: | ---: | --- |
| -6 | .00002 to .0002 | .000080 | .000075 | Deep black separation, no lifted floor |
| -4 | .0008 to .003 | .001062 | .001275 | Shadow body |
| -2 | .018 to .035 | .008225 | .020125 | Open lower mids |
| 0 | .14 to .17 | .108484 | .147707 | Brighter finished center |
| +2 | .44 to .54 | .481260 | .471859 | Retain bright-tone body |
| +4 | .70 to .80 | .711742 | .744726 | Restrained upper highlights |
| +6 | .90 to .96 | .891044 | .928271 | Bright-source separation |
| +8 | .97 to 1.0 | .980920 | .985068 | Approach white, no forced clipping |

Composite middle slope is `d log2(display-linear Y) / d input EV`, measured at
zero with a +/-0.125 EV difference. Target 1.05..1.35; existing standard 1.45309,
reference proposal 1.11749. This is not density gamma or ACES's internal J slope.

The issue is not simply insufficient contrast everywhere. Existing standard
keeps +2 highlights in the desired band but puts -2 lower mids too low and the
center too dark for this chosen finished appearance. The proposal opens those
regions without applying a fixed shift to every highlight or changing the palette.

## Feasibility Proposal

Use existing scene-EV PCHIP with these explicit input/output anchors:

```text
(-12,-12), (-8,-7.75), (-5,-4.65), (-3,-2.85), (-2,-1.65),
(-1,-.55), (0,.5), (1,1.55), (2,2.55), (4,4.15),
(6,6.15), (8,8), (12,12)
```

Thirteen knots fit the existing sixteen-knot contract and displacement bounds.
No nonzero black floor, automatic exposure, new chroma rule or spatial correction.
The toe is shaped through low exposure, not a claim of chemical density saturation.
Upper mapping and the single final view jointly produce roll-off; unit-slope tails
remain disclosed, not advertised as an asymptotic material shoulder.

The report samples positivity/monotonicity and tests exact viewed black. Full native
analytic monotonicity, derivatives, joins, signed/HDR and black must still be
qualified before using these knots in a photographed native candidate. No native
profile or shipping curve was changed in this milestone.

## Reference Tool And Tests

`tools/finished_tone_reference.py` reads retained native synthetic controls, uses
the existing SciPy PCHIP reference with native float/PCS conventions, then the
unchanged OCIO CPU view and independent metrology. Identity/gentle/standard/firm
tone-only buffers replay **bit-exactly** against all retained native samples over
EV -16..+16. This validates baseline replay, not native implementation of the new
proposal. Existing curves miss the proposed targets visibly in the report; misses
are not suppressed. The proposal meets all eight neutral bands and the middle
slope band in this reference evaluation only.

Schema: `dfee.finished-tone-reference.v1`. The target is
`dfee.finished-tone-target.v1`. New output required; invalid controls, nonfinite
data, malformed/descending knots, incompatible view, native replay disagreement
or mutation fail visibly. Provenance includes target/tool/control hashes and the
full pinned view/metrology identities. No RAW decoded or new photographic render
created. Reports-only 4 MiB session budget; active dependencies/build reused.

Evidence: `test-outputs/finished-tone-targets-verified-20261127/report.json` (the
earlier base and `-final` runs are preliminary snapshots). Thirty focused target,
curve, exposure, readout-audit and depth-runner tests pass. Native code is unchanged;
no new native, desktop or full legacy-app regression pass is claimed here.

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py -m unittest tests.test_finished_tone_reference tests.test_curve_reference
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/finished-tone-NEW --limit-mib 4 -- $py tools/finished_tone_reference.py --output test-outputs/finished-tone-NEW --controls test-outputs/curve01-shadow-v2-20261127/controls/report.json
```

This is an offline diagnostic, not an endpoint or new app control. No native,
desktop, installer, saved-edit or source-photo change. The larger preexisting
legacy app regression failures remain open, as recorded in implementation 18.

## Subsequent Implementation

The following batch is now complete in [implementation 19](implementation-19.md):
native qualification and five-case photographic review support accepting this as
the next offline tonal foundation. The original target JSON remains a proposed,
authored specification; its historical `not_performed` field describes the target
snapshot, not current qualification. No app/default promotion or measured-film
claim follows. The sequence below records the approved implementation scope.

## Approved Implementation Scope

1. Add one explicitly experimental native profile that copies standard v2 palette
   and depth unchanged and replaces only its tone knots. Retain all existing IDs.
2. Verify native samples/derivatives against this reference, with analytic native
   monotonicity, exact black/disabled bypass, signed/HDR, locality, neutral/cast
   ownership, source immutability and exposure-stage checks.
3. One three-arm photo comparison: retained standard at zero readout, standard at
   +0.5 readout as the already-understood control, and the new tone at zero readout.
   Five cases, native crops, same camera conversion/input placements/palette/view.
   Decode once per case; reuse material for late-EV control. No full-resolution
   export, unbounded profile sweep, sharpening, grain or glow in this gate.
4. Inspect lower-mid visibility and skin, foliage/color depth, sky/cloud separation,
   saturated petals/red paint, night atmosphere and clipped source boundaries.
   Neutral targets passing does not authorize automatic whitening or prove colored
   highlight roll-off. Record numerical versus visual failures independently.
5. Accept/revise/hold after that batch, with at most one bounded revision. If the
   target itself is rejected, revise it explicitly rather than conceal that with
   a per-image exposure fit. No app default promotion follows automatically.

Check aggregate headroom before the photographic producer; the current corpus is
near its 1 GiB limit. Plan compact retention/individual case sessions first,
preserving baselines and user photos. Do not spill new tests onto C: or enlarge the
aggregate cap. This target milestone intentionally needs only a compact report.
