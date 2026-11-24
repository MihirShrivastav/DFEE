# Grain Control Response Review

Status: investigated; rendering changes proposed for review, not implemented.

Superseded: user approved implementation. See
[TEX-01F results](2026-11-24-grain-control-response-results.md) for actual changes,
evidence, compatibility decision and remaining work; the text below is the original
proposal, not current implementation status.

## Report And Findings

The user's portrait at strength 2, size 2 and roughness 1 shows fine grain but
insufficient useful control range. TEX-01E established visible zoom grain, not
acceptance of the three controls' response. Do not treat that test as full success.

Current UI values reach the native request and solver as explicit overrides.
The enabled structure renderer contains three separate range limitations:

- Strength uses `s / (1 + 0.6*s)` before a density sigma cap of 0.115.
  For Portra 800, an illustrative pixel with density modulation 1 and no tonal
  taper has pre-cap sigma 0.1336 at strength 1 and 0.1943 at strength 2; both
  become 0.115. Actual clipping coverage depends on pixel tone and must be measured.
- Size uses `0.24 + 0.16*sqrt(size)` before resolution scaling. On a 4320px-wide
  source, fine sigma grows from 0.7401 at size 0.48 to only 0.9835 at size 2.
  This is a kernel parameter, not a measured grain diameter. Area reduction
  further filters these small structures in the 2048px draft preview.
- Roughness changes the fine/coarse mixture by only 0.08 across its whole range.
  At size 2 its weight moves from 0.78 to 0.86. The earlier nonlinear shaping
  branch is explicitly disabled for the new structure model. It is not a broken
  UI connection, but the remaining effect is narrow.

Evidence: `solver.cpp` grain override block; `grain_field_candidate.inc` field
generation and sigma calculation; `grain_structure_candidate.inc` kernel mapping.
No new photo exports or visual parameter sweep have been run for this review.

## Proposed Bounded Work

1. Capture a fixed-seed, one-control-at-a-time sweep on this portrait, a smooth
   neutral ramp and a second real scene. Compare stock defaults, middle and maximum
   settings in lossless detail preview and full-resolution export crops. Record
   residual amplitude, spatial correlation, low-frequency blotching and mean shift.
2. Preserve the approved fine-grain appearance around stock defaults. Replace the
   compressed upper strength response with monotonic headroom and a bounded safety
   response that does not flatten the useful top half. Do not simply remove bounds.
3. Widen the upper size range through an anchored mapping. Test a wider single-scale
   kernel first; compare a restrained multiscale alternative only if it produces
   cloudy texture or excessive filtering cost. Avoid reverting to the old blotches.
4. Give roughness a distinct texture-distribution role rather than making it a
   second strength/size control. Compare bounded distribution shaping against
   mixture-only shaping; normalize energy and check highlights/shadows for bias.
5. Keep identical source-coordinate generation for preview/export, existing tile
   reuse, deterministic seeds and bounded memory. Measure kernel cost on size
   changes separately from warm strength edits. Laptop timing is not a release veto.
6. Add parameter-response regression tests. Review real-photo comparison sheets,
   document intentional compatibility changes, then integrate and rebuild. Do not
   weaken old goldens or claim calibrated physical particle behaviour.

## Acceptance And Risks

Increasing strength must measurably increase texture across representative tones
without a long flat upper range. Size must visibly change characteristic scale;
roughness must change texture character at comparable amplitude. Maximum settings
should be visibly stronger than defaults, without destroying skin, adding coloured
speckle or creating low-frequency clouds. Numerical thresholds should be set from
the baseline sweep and visual review, not chosen after candidate results to force
a pass. Preserve zero-strength bypass, deterministic output and stock distinction.

Existing saved edits may intentionally render differently above default settings;
versioning/compatibility must be decided before shipping a new mapping. Broader
kernels may increase cold field cost. Full-resolution ROI preview remains separate:
do not inflate preview-only strength to conceal its current 2048px draft ceiling.

No implementation or rebuild in this review. Next step: approve this bounded
control-response correction, then run the baseline sweep before changing formulas.
