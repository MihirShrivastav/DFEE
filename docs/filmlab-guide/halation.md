# Halation and Bloom

## Intent and distinction

Halation is modeled as a warm/red contribution spreading around eligible bright
regions. Bloom is a separate, softer highlight spread. They are artistic,
stock-driven RGB approximations, not a spectral simulation or a reliable
classifier of lamps, reflections and the sky. The appearance also depends on
the light source, surrounding colors, input headroom and display resizing.

## Current implementation

The solver resolves stock halation strength, trigger, inner/outer radii, warm
core and red fringe together with user controls. In filmic modes,
`FilmRenderer::build_filmic_halation_source` constructs source data and
`apply_filmic_halation_bloom` applies it. `parity_v1` uses the legacy
`apply_halation_bloom` path. See [session.cpp](../../cpp_engine/src/session.cpp),
[renderer.cpp](../../cpp_engine/src/renderer.cpp) and
[solver.cpp](../../cpp_engine/src/solver.cpp).

For stocks opting into `halation.scene_response`, the source can be captured
before pre-film normalization, with placement and film-exposure shifts accounted
for. Bloom can be captured separately after development/normalization. The
source transport uses bounded proxies and scale-aware diffusion rather than
allocating full-resolution blur planes for every component. The scene-response
path includes authored source/contrast heuristics; inspect current code and
profile flags before assuming a particular trigger applies to every stock.
Some reference configurations also enable early compositing.

The user-facing controls are Strength, Threshold, Saturation and Color for
halation, and Amount for bloom. Strength scales an existing stock response;
it does not guarantee a strong ring for a stock with no active halation.
Threshold changes eligibility, while color/saturation affect halo appearance,
not recovery of missing source energy. Bloom is independently controlled.

## Review and constraints

Test small white and colored lights, larger emitters, reflective daylight edges,
clouds and ordinary saturated surfaces. Review red/core/fringe color, radius,
localization and interaction with bloom, not just overall brightness. The
scene-response approach has documented rejected iterations and imperfect
large-source discrimination; do not present any one historical candidate as a
universal solution. Relevant records include the
[source diagnosis](../research/2026-11-25-halation-source-diagnosis.md),
[transport review](../research/2026-11-25-halation-transport-review.md), and
[800T research](../film-look-development/halation-research-800t.md).
