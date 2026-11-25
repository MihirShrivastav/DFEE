# Online Research: Colored Clipped Highlights

Reviewed: 2026-11-25. Research only; no rendering changes or new experiments.
Use alongside the [four-camera measurements](new-clipped-highlights-20261125-findings.md)
and [REL-01 proposal](raw-highlight-reliability-v1-plan.md).
The linked new-photo report covers three Bayer cameras; the earlier Fuji diagnosis
supplies the fourth camera, not an additional new test in this research session.

## Findings Supported By Primary Sources

### A Known RAW-Processing Problem

[darktable's highlight documentation](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/)
explains that clipping damages channel proportions and white balance can amplify
the resulting false color. Its example is pink highlights after green clips.
It also warns that incorrect camera white points can discard valid data and that
clipping other channels to suppress the cast can introduce hue changes.

This describes a general mechanism, not an X-Trans-only defect. It is consistent
with our observations, but does not independently validate our sensor thresholds.

### Why Scene-Referred Rendering Exposes It

[darktable's 4.0 engineering explanation](https://www.darktable.org/2022/07/darktable-4.0/)
explicitly notes that greater chromaticity preservation can retain invalid clipped
colors previously concealed by stronger highlight desaturation. Its reconstruction
discussion also describes limits for large/complex areas and the Bayer-only nature
of that guided-Laplacian implementation.

Inference for DFEE: removing the old cap/look/tone behavior exposed an input-handling
gap. A linear technical conversion is not by itself a finished photographic RAW
renderer. Neither a scene-referred workflow nor the ACES reference is disproven by
the presence of an upstream invalid color. No source establishes that Lightroom's
internal method is identical to our Adobe-compatible implementation.

### White-Level Errors Are A Separate Possible Cause

[LibRaw's API notes](https://www.libraw.org/docs/API-notes.html#incompatibilities)
describe colored highlights when the processing maximum is underestimated.
[Its parameter reference](https://www.libraw.org/docs/API-datastruct-eng.html)
documents maximum adjustment and the distinct clip/unclip/blend/rebuild modes.
These are not synonymous with recovering physically saturated sensor samples.

DFEE implication: retain separate white/black/scale domains and check threshold
interpretation. Do not disable automatic maximum adjustment as a guessed remedy;
the notes describe why it was introduced. Our current existing path uses default
adjustment, not the parked fixed-headroom candidate. These documents do not prove
that a wrong maximum is the primary cause in our four measured examples.

### Established Approaches And Failure Modes

[RawTherapee's official RawPedia exposure documentation](https://rawpedia.pixls.us/exposure/)
distinguishes missing-channel estimation from compression of existing highlights.
It documents neutral luminance recovery, color propagation, inpaint-opposed and
CIELab approaches. Neighborhood methods can borrow the wrong color or produce
patterns, and processing cost varies. This supports comparative tests, not an
assumption that a more elaborate method always produces a better photograph.

[vkdt's developer documentation](https://jo.dreggn.org/vkdt/src/pipe/modules/hilite/readme.html)
describes multiscale RAW inpainting: exclude clipped donors, normalize remaining
contributions and use surviving channels when recombining estimates. It explicitly
exposes softness/desaturation tradeoffs and references Bayer/X-Trans processing.
Its architecture is not a drop-in CPU dependency for our app; layout behavior,
licensing and implementation cost require review before reuse.

[Rouf, Lau and Heidrich, PROCAMS 2012](https://www.cs.ubc.ca/labs/imager/tr/2012/GradientDomainColorRestoration/)
provide a research example combining boundary hue estimates with gradients from
unclipped channels. The author's project page/abstract was inspected. PDF retrieval
failed, so no equation-level reproduction or detailed numerical claim is made here.
The method's use of boundary evidence is not proof that missing source information
is uniquely recoverable.

## Important Local Integration Constraint

Rechecked `cpp_engine/src/dcp_developer.cpp`: the technical path requests unity
LibRaw multipliers, camera/automatic WB disabled and highlight mode zero; its DCP
characterization applies WB later. In the
[pinned LibRaw scale_colors implementation](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_utils_dcrdefs.cpp),
highlight mode affects scaling using internal pre_mul values.

Consequently, do not assume toggling LibRaw highlight modes supplies a correctly
integrated replacement in our separate-WB pipeline. The actual gain/domain/order
contract must be checked. A normal LibRaw-developed control can be informative
without being treated as ground truth or silently changing the technical baseline.

## Recommended Scope, Not An Implementation Approval

1. Keep the existing cause verdict. The literature corroborates the mechanism;
   no need for another lamp-only diagnosis or a broad normalization sweep.
2. Implement the bounded evidence/truth tests in REL-01A/B, including correct
   threshold domains and valid saturated-color controls. No sensor-calibration
   claims without the missing calibration evidence.
3. Benchmark a small set of established conservative highlight-handling methods
   as controls before inventing a custom reconstruction solver. Verify their
   assumptions against our WB order, CPU environment and both CFA layouts.
4. Where partial information survives, test constrained channel-based estimates.
   Where all channels are unreliable, review a separate conservative photographic
   rendering policy; do not promise original radiance, color, spectrum or detail.
5. Keep measured exposure and inferred/display appearance separate, particularly
   before halation. An attractive reconstructed core is not measured light energy.

Success means clean, predictable photographs without damaging valid colors, not
maximal HDR reconstruction. Actual image review remains necessary. These findings
refine the evaluation order; they do not authorize code copying, app promotion,
blanket whitening, parameter fitting to one photo or a costly new solver.
