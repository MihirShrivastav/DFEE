# FilmLab Technical Guide

This is a current-code-oriented guide to FilmLab's analysis, rendering and
controls. It does not replace the historical experiments and validation reports.
The descriptions reflect the workspace source as inspected on 4 December 2026;
build flags, requested versions and stock settings determine the path actually run.

## Contents

1. [Image analysis](image-analysis.md): legacy and v2 analysis, measurement
   provenance, masks, solver handoff and the separate research implementation.
2. [Emulation pipeline](emulation-pipeline.md): input, render plan, effect
   versions, stage order, preview and export.
3. [Halation and bloom](halation.md): sources, scattering, compositing,
   controls and limits.
4. [Grain](grain.md): classic and correlated models, tonal behavior, sampling,
   preview and export.
5. [Film profiles](film-profiles.md): design principles, schema groups and
   validation.
6. [Application controls](application-controls.md): photographer-facing
   controls and a link to the complete user guide.

## Version names are independent

- `scene_analysis_version` 1 and 2 are analysis/consumer behavior versions.
  The native request defaults to 1; the desktop explicitly requests 2.
- `effect_pipeline_version` identifies the renderer: `parity_v1`, `filmic_v2`,
  `filmic_v3` or `filmic_v4`. Desktop requests `filmic_v4`. An empty native
  request uses `parity_v1`.
- A stock's V2 label is a stock-profile revision, not an analysis version or
  renderer version. Grain's classic/correlated choice is another independent
  setting.
- The separate `SceneInput`/`SceneAnalysis` research path is not synonymous
  with the desktop's `scene_analysis_version=2`.

See [session.cpp](../../cpp_engine/src/session.cpp),
[EngineController.cpp](../../desktop/src/EngineController.cpp) and
[scene-analysis-v2-contract.md](../research/scene-analysis-v2-contract.md).

## Reading evidence

Stock parameters and creative approximations are not measurements of a specific
film negative. A photograph of film also includes exposure, lighting, lens,
processing, scanner or print, and grading. Historical reports and golden images
document individual tests, not universal photographic accuracy. Never infer
unavailable clipped detail or a measured spectral response from RGB alone.
