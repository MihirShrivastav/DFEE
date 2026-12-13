# Spot Removal: Physical Dust Repair, Patch Healing and Shoot-Wide Detection

Date: 2026-12-13. Status: draft for approval.

## Intent

Film Lab has no retouching. Sensor dust is the first fix the user needs, and spot removal is to
come before any other local tool. The goal is a classical (non-learned) tool that is better than
Lightroom's dust and spot removal on the cases that matter. It should repair dust rather than paint
over it, find dust across a whole shoot rather than one photo at a time, and heal before the film
look so the grain stays continuous. General removal (brush strokes, objects), as Lightroom does it,
comes later and reuses the same engine.

## Decisions Already Made

- **Classical CV only.** No learned inpainting model, no ONNX runtime, no model download.
- **Approach B**, phased:
  1. Click-to-heal with dust repair and patch fill, Visualize Spots, and spot sync.
  2. Automatic dust detection, per photo and across a shoot.
  3. Brush-based general removal on the same fill engine.
  This spec designs all three and commits Phase 1 to build. Phases 2 and 3 get their own plans.
- **Spots live in source coordinates, and healing runs before the film stages.**
  - "Source coordinates" means the uncropped, unrotated original. Crop, straighten, rotation and
    flip are applied last, as today.
  - This follows the industry order: darktable's legacy default runs retouch well before crop,
    and Adobe's edit-order guidance puts heal and spot removal ahead of Geometry and Crop.

## Goals

**Phase 1.** A spot is repaired by one of three modes. **Auto** is the default; it picks Repair or
Heal per spot, and the user can override it.
- **Repair (dust).** Sensor dust attenuates light. It does not replace it.
  - Model the observed image as `I = α · U` inside the spot, where α is a smooth,
    near-colourless transmission (Zhou & Lin, CVPR 2007).
  - Estimate α from the spot against its surrounding ring and divide it out, so the real detail
    under the dust is recovered.
  - Use this only while the transmission stays above a floor. Where dust is nearly opaque, that
    part of the spot falls back to Heal.
- **Heal.** Patch-based fill from a source region, then gradient-domain (Poisson) blending into the
  surroundings.
  - The source is chosen automatically by patch similarity along the spot's border.
  - The user can drag the source handle to choose it instead.
  - The fill copies real patches, with their texture and grain, and never blurs.
- **Clone.** A straight copy of the source, with feathered edges and no colour or brightness
  matching, for cases where Heal blends wrongly.

Phase 1 also includes:
- **Interaction.** A Spot tool on the canvas, beside Crop:
  - click to place a spot at the current brush size;
  - drag to size it as you place it;
  - `[` and `]` resize the brush; size is shown in pixels of the original image;
  - select, move, delete, and change the mode per spot;
  - each spot gets a draggable source handle, joined to it by a line;
  - Undo works through the existing history.
- **Visualize Spots.** A toggle with a threshold slider that shows a high-pass,
  contrast-normalised view of the photo. Dust stands out as soft dark discs. It is shown in the
  canvas, is not exported, and works with any stock.
- **Sync spots.** Copy one photo's spots to others. In the same body, spots land at the same
  sensor position.
  - Phase 1 places them as copied.
  - Phase 2 re-fits each copy to that photo (see below).
  - **Copy look / Paste look stays as it is.** Spots are per photo, like crop, and do not travel
    with a look or preset.
- **Preview and export parity.** Same spots, same result at any preview size, within the
  existing parity budget.

**Phase 2: detection.**
- **Per photo.** Multi-scale blob detection (difference of Gaussians) on a flattened, normalised
  luminance. A candidate must be:
  - darkening;
  - low contrast;
  - roughly round;
  - near-colourless;
  - sized to match the aperture (soft and wide at f/4, small and sharp at f/16, from EXIF
    f-number).
  Each candidate gets a confidence, and candidates are proposed as suggestions for the user to
  accept or reject, never applied silently.
- **Shoot-wide.** Across photos from the same camera body (EXIF serial and model) in a folder or
  selection, candidates at the same sensor position (after any rotation in the camera) are
  clustered.
  - A position that recurs across many frames is confirmed dust, even where single-photo
    confidence was low.
  - Confirmed positions are proposed in every frame, including frames where the dust sits on busy
    texture.
  - Prior art: FotoNation's multiple-occurrence dust patents (filed 2003).
- **Re-fit on sync.** A synced spot is re-centred and re-sized within a small window per photo,
  as Lightroom re-detects on paste.

**Phase 3: general removal.**
- Brush strokes as the mask, filled by the same Heal engine.
- At larger sizes, the source search runs multi-scale (coarse to fine), so structure carries
  across.

## Non-goals

- Learned or generative inpainting.
- Film-scan dust and scratches (Digital ICE style). Phase 2's detector is for sensor dust, but the
  architecture should not prevent a later scan mode.
- Lens and perspective correction. When they arrive, they sit between healing and crop.
- Red-eye removal, frequency-separation skin retouching, and content-aware move or extend.

## Anti-goals

These would make the work a failure even if every test passes:
- a visible smooth or grainless patch where a spot was healed;
- a repaired dust spot that shows a halo or a brightness ring;
- a repair that shifts colour;
- spots that drift when the crop, straighten or rotation changes;
- the tool silently changing a photo, whether by applying detected dust without the user
  accepting it or by pasting spots through Copy look;
- a spot edit that makes the whole film look re-render slowly while the user drags.

## Constraints

- **Engine.** C++ in `cpp_engine`, with OpenCV already a dependency. OpenCV's
  `seamlessClone` and Poisson solvers may be used for blending.
  - `cv::inpaint` (Telea / Navier-Stokes) is allowed only as a micro-fallback for spots a few
    pixels across, never as the fill.
- **Patent caution (not legal advice).** Do not use Adobe's PatchMatch code; it is licensed for
  research only. Build the fill on published, older patch-completion methods: Wexler et al.,
  iterative patch voting, with our own nearest-neighbour search. Record in the engine docs which
  publications each part follows. A formal patent check before release is the user's call.
  - Microsoft's dust family (US9508131) is listed as expired, fee related.
  - FotoNation's 2003 multi-image dust patents are past their 20-year term.
- **Data model.**
  - Spots are a per-photo list in the edit state, stored as a structured value under one new key.
    Each spot holds:
    - centre x, y, normalised to source dimensions;
    - radius, normalised to the source's long edge;
    - mode (`auto`, `repair`, `heal`, `clone`);
    - source offset, normalised (heal and clone only);
    - feather, 0–1;
    - opacity, 0–1;
    - an `origin` (`manual` or `detected`) and a stable id.
  - The key is treated as geometry-like by Copy look, presets and Reset. That is, it is excluded,
    as `isGeometryKey` does today.
- **Pipeline placement.** Spots apply to the scene-linear input image after decode and
  development, and before the film stages (scene analysis, curves, grain, halation). For TIFF
  input, which is already rendered, they apply at the same point.
  - Scene analysis and Auto scan therefore see the healed image. That is correct: the dust should
    not influence metering.
- **Interactivity.**
  - The heal runs on a working region: the spot, its ring and its source.
  - It sits before the film stages, so the result is cached and only the stages after it re-run.
  - While a spot is being dragged, the preview may heal on the draft proxy.
  - The full-quality heal runs on release.
  - Each heal is bounded by its region, so many spots stay fast.
- **Export.** The heal runs at full resolution within the existing export memory budget, region
  by region. No full-frame intermediates are allocated per spot.
- **Tests.** Engine tests use throwing checks, never a bare `assert`, because Release compiles
  asserts out. UI is checked with an offscreen `DFEE_UI_SCRIPT`, never by global input injection.
- **Reviewing results.** Review renders are ~1024 px preview JPEGs named `<stock>_<subject>.jpg`.
  Verification runs stay minimal.
- **Repo rules.** Never add Co-Authored-By lines; stage only our own files; rebuild Release.

## Approaches Considered

| Approach | Trade-off | Decision |
| --- | --- | --- |
| A. Wrap OpenCV `inpaint` and `seamlessClone` | Fast to build; blurs anything over a few pixels; below Lightroom | Rejected |
| **B. Physical dust repair + patch synthesis + shoot-wide detection, phased** | Most work; it repairs dust (recovers detail), finds dust robustly, and keeps grain continuous | **Chosen** |
| C. B without shoot-wide detection | Simpler; matches Lightroom's per-photo detection | Rejected: it gives up the main advantage |
| Learned inpainting (LaMa via ONNX) | Best on large objects; +100–200 MB, a new runtime, licence review | Rejected by the user (classical only) |

## Quality Bar (Phase 1)

Each is checked on synthetic tests and on real photos:
1. **Synthetic dust, both ways.**
   - Repair: attenuation discs (α 0.6–0.95, soft edges) on textured and flat crops must be
     undone. The median error inside the spot, after repair, should be within the image's own
     noise level.
   - Heal: the same discs, healed instead, must leave no visible edge. The difference between the
     gradient energy in the spot and in its ring must be under a set bound.
2. **Grain continuity.** On a film render with grain, the grain statistics (high-pass variance)
   inside a healed spot match those in the ring within 10%.
3. **Geometry invariance.** Changing crop, straighten or rotation moves the healed result with the
   image, pixel for pixel, within interpolation error.
4. **Parity.** Preview against export is within the existing session parity thresholds.
5. **Real photos.** A sky with dust, and a textured subject with a blemish, are judged against
   Lightroom-style expectations on a review sheet.

## Calls Made in Writing This (Correct Any)

- **Coordinate frame.** Spot coordinates are in the decoded image as the engine sees it before
  geometry, with the camera's EXIF orientation already applied. Shoot-wide detection maps back to
  sensor orientation, using EXIF, only to cluster positions.
- **Auto mode.** Repair when the estimated transmission stays above the floor and the attenuation
  is near-colourless. Otherwise, Heal. Each spot shows which mode was chosen.
- **Where the controls live.**
  - The Spot tool sits in the canvas toolbar next to Crop, with a strip like the crop toolbar's
    (brush size, mode, Visualize, threshold, Clear spots).
  - "Sync spots to selected" is in the filmstrip's context menu, beside the existing
    copy and paste look actions.
- **Applies with every stock**, including "No film".
- **Undo.** Each placed, moved, resized or deleted spot is one history step.

## Left to the Builder (Plan Stage)

- The exact α estimator: a radial profile fit or a smooth low-order surface. Also the colour
  consistency weighting and the transmission floor.
- The patch size, the pyramid levels and the nearest-neighbour search strategy, within the patent
  caution above.
- How the heal cache integrates with the session's existing stage checkpoints.
- The canvas overlay implementation, keyboard shortcuts and the tool icon, which comes from
  Phosphor.
- The Visualize Spots filter parameters.
