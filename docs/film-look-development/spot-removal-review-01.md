# Spot Removal Review 01

Date: 2026-12-13. Branch: `feat/spot-removal`.

## What Was Compared

- **Subjects:** `skyline_b` (6113122560.nef: sky, glass and brick) and `portrait_market`
  (5817471007.rw2: dark clothing, hair, painted wall).
- **Inputs:** each RAW developed with no film to a 16-bit sRGB TIFF at a 2400 px long edge.
  Synthetic sensor dust was multiplied onto it in linear light. There are six soft
  attenuation discs (α 0.55–0.9, radius 0.4–1.2% of the long edge, cosine edge over the
  outer 40%) and one opaque blemish (α 0.06, radius 0.6%).
- **States:** dust; dust with Auto spots (on each speck, 1.3× its radius, the source
  chosen by the engine); clean. All three went through the real session on the TIFF
  path, under `velvia_100` and `portra_400` (filmic_v5, analysis v2, Auto scan, as shot).
- **Measured on 2048 px detail renders, per spot, in 8-bit units:**
  - RMS of healed − clean inside the speck;
  - the clean render's own high-pass RMS there (noise);
  - the high-pass variance ratio healed / clean (grain);
  - the floor: healed − clean away from every spot. Render-to-render, this is the
    smallest difference the measurement can resolve.
- **Tooling:** `tools/spot_removal_review.py`, the `DFEE_SPOTS` and
  `DFEE_EXPORT_LONG_EDGE` options of `dfee_bespoke_portra800`.
- **Evidence kept in `test-outputs/spot-review-01/`:**
  - preview JPEGs `<stock>_<subject>_{dust,healed,clean}.jpg`;
  - 4× crops `<stock>_<subject>_crop{1,2}.jpg` (dust | healed | clean);
  - `spot_review.json`.

  The TIFFs and detail renders were deleted after measuring.

The dust is synthetic and the spots sit exactly on it. Nothing here is a claim of accuracy.

## Fixed During the Review

The first run left a visible ring and a lighter core on plain sky after Repair. There
were two causes, each now covered by `test_repair_removes_rim_of_smaller_speck`:

1. Repair faded its correction over the feather band. A speck drawn smaller than its
   spot has its rim in that band, so the rim stayed. Repair now ignores Feather: the
   estimated attenuation already fades to 1 at the speck's edge.
2. The attenuation estimate low-passed the inside of the spot at r / 4, which smeared
   the speck's steep rim. It now uses r / 12. The radial median does the rest of the
   noise rejection.

Repair RMS before → after (velvia_100 / portra_400):

| Spot | Before | After |
|---|---|---|
| sky 0 | 1.81 / 2.83 | 1.30 / 2.48 |
| sky 1 | 4.02 / 6.77 | 1.68 / 3.90 |
| sky 3 | 6.51 / 7.80 | 4.25 / 4.31 |

A third change was tried and reverted: estimating small spots on an upsampled patch. It
did not move the 2048 px numbers and over-brightened one speck at preview size.

## Results (after the fixes)

Floor: velvia_100 1.32 / 0.90, portra_400 2.75 / 2.42 (skyline / portrait).

| Subject, spot | Mode | α | Dust RMS | Healed RMS (V / P) | Verdict |
|---|---|---|---|---|---|
| sky 0 | Repair | 0.85 | 5.6 | 1.30 / 2.48 | at the floor |
| sky 1 | Repair | 0.65 | 13.9 | 1.68 / 3.90 | faint halo on Velvia |
| sky 3 | Repair | 0.63 | 16.0 | 4.25 / 4.31 | faint halo on both |
| portrait 3 | Repair | 0.70 | 1.5 | 0.43 / 1.35 | below the floor |
| portrait 5 | Repair | 0.81 | 1.8 | 0.69 / 1.53 | below the floor |
| sky 6 | Heal (blemish) | 0.06 | 88.0 | 41.7 / 31.5 | removed; glass mullion redrawn slightly off |
| portrait 6 | Heal (blemish) | 0.06 | 7.1 | 0.86 / 1.29 | invisible |
| portrait 2 | Heal | 0.64 | 5.6 | 2.83 / 3.24 | clean |
| portrait 0 | Heal | 0.62 | 0.6 | 1.70 / 3.38 | dust was barely visible; heal is a slight change |
| portrait 1 | Heal | 0.65 | 0.7 | 8.33 / 14.35 | **worse:** a smudge in dark hair where the dust hardly showed |
| portrait 4 | Heal | 0.85 | 6.1 | 37.1 / 35.7 | **worse:** a dark patch on a light edge |
| sky 2 | Heal | 0.90 | 5.8 | 54.9 / 46.5 | **worse:** a glazing bar shifted |
| sky 4 | Heal | 0.63 | 21.1 | 91.4 / 75.9 | **worse:** a broken diagonal strut |
| sky 5 | Heal | 0.57 | 26.4 | 35.1 / 32.6 | **worse:** window stripes copied onto plain brick |

**Against the plan's criteria:**
- **Repair RMS ≤ 2.5× noise.** Met against the floor on 6 of 8 renders. It is not met on
  sky spot 3, or on sky spot 1 under Portra, where a faint halo remains.
- **Grain within ±10%.** Not met as a rule. The ratio ranges 0.47–3.3 on the sky, where
  the clean high-pass is under one code value, so it is quantisation-bound there. On
  textured areas it is 0.95–1.23 (repair) and 0.85–1.18 (heal on texture).

## Findings for the Next Round

1. **Heal on structure is the weak point.** The source search scores only a ring around
   the spot, so it can pick a patch whose ring matches but whose interior holds other
   structure (stripes, struts). Dust only attenuates what is under it, so the target's
   interior gradients still carry information. Scoring them, as well as the ring, is
   the established next step (exemplar-based matching as in Criminisi et al. 2004).
   It needs research and approval first.
2. **Auto sends dark or edge-crossing specks to Heal.** The Repair validity test rejects
   a ring whose luma CV is above 0.6, and in dark hair or across an edge that rejects
   specks Repair would handle. A model-fit test would be better: angular agreement of
   the estimated profile, alongside the colour spread already used.
3. **A faint halo on high-contrast stocks.** Velvia amplifies the remaining repair error
   on plain sky. It is about 3× the render floor on one speck in four.
4. **Preview scale.** At 1024 px the specks are 4–8 px in radius, so the preview heals
   coarser than export. Check exports before judging a spot.
