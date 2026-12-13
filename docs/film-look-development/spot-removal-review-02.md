# Spot Removal Review 02: soft dust, strokes, Find dust

Date: 2026-12-13. Branch: `feat/spot-removal`.

## What Prompted It

User testing after beta.17 found three problems:
- spots often removed only part of a speck;
- irregular marks such as floaters could not be removed;
- there was no way to find dust across a frame.

The test frames were two Sony RAWs from a trip (`E:/vietnam`, DSC07950 and DSC08555).
Both have many large, soft dust shadows in the sky.

## Partial Removal

**Cause.** `find_speck` sized a spot from the speck's dark core, about 40 px in radius
on DSC07950. The soft shadow around the core reached about 75 px, so a ring was left
behind.

**Fix.** `cover_soft_shadow` grows the radius out to the shadow's extent:
- it measures the radial median of log luma against a plane fitted to a background annulus;
- it walks outward until the profile stays below `max(6% of the peak, 2.5σ/√n)` for 3 rings.

Tests: `test_find_speck_covers_soft_dust`, `test_soft_dust_removed_without_ring`.

## Strokes (Brush)

A spot may now carry a path, a polyline of offsets from its anchor:
- every distance the engine measures from the spot is measured from the polyline instead of the centre;
- a stroke heals from one source, which the engine chooses clear of the stroke itself;
- strokes are never repaired: Auto treats them as Heal.

Tests: `test_stroke_heals_floater`, `test_stroke_source_clear_of_stroke`.

## Find Dust

**Method.** Scale-normalised Laplacian-of-Gaussian blob detection on log luma at 1600 px or less:
- twelve scales;
- a per-scale threshold from the noise (MAD) in plain areas;
- a Hessian ratio test that rejects ridges and edges;
- non-maximum suppression across scales.

A candidate is kept only when the ring around it is plain:
- no busy texture, judged against a local noise floor capped at 4× the global floor;
- an even surround (upper-half spread);
- not near the frame edge.

Each kept blob is then refined with `find_speck`, and its radius is grown to cover the soft shadow.

**Tried first and dropped:** a top-hat threshold with connected components. On real sky
the noise baseline merged into one component, and roof edges crowded out the seeds.

**Results at preview size, sensitivity 0.5:**
- DSC07950: 64 spots in about 1.2 s.
- DSC08555: 26 spots in about 2.2 s.
- Water, foliage and roofs gave no spots, and most visible dust was found.

**Limits:**
- of two specks close together, one is sometimes missed;
- a few strong specks next to structure are missed;
- a few small hits are doubtful;
- a heal circle that overlaps a neighbouring speck heals it only partly.

The user is told to check the result, and one Undo removes all of the added spots.

**Evidence.** Preview renders with their spot lists are in
`test-outputs/spot-vietnam-<round>-<frame>-{before,after}/`, in `out.jpg` and `dust.txt`.
They are regenerable: run `dfee_bespoke_portra800` with `DFEE_FIND_DUST` and
`DFEE_FIND_DUST_OUT`.

## Sources

- T. Lindeberg, "Feature detection with automatic scale selection", IJCV 30(2), 1998:
  scale-normalised LoG and scale selection.
- D. Lowe, "Distinctive image features from scale-invariant keypoints", IJCV 60(2),
  2004, §4.1: the Hessian edge-response test (r = 10 there; 3 here, for round dust).
- US 7536045 and US 11847766: dust detection by morphological top-hat (the approach tried first).
- P. Pérez, M. Gangnet, A. Blake, "Poisson image editing", SIGGRAPH 2003: the heal blend.
- C. Zhou, S. Lin, "Removal of image artifacts due to sensor dust", CVPR 2007: dust as
  attenuation, behind Repair and the soft-shadow model.

**Reuse decision.** These are textbook detectors with no library dependency to add. The
OpenCV `SimpleBlobDetector` thresholds the image at several levels and groups connected
components. That is the step that failed on real sky; it was not tried separately. The LoG pipeline above is the established
alternative.
