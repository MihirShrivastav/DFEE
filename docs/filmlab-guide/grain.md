# Grain Engine

## Models and selection

Grain is a deterministic, stock- and control-dependent texture approximation,
not a reconstruction of individual silver grains or a measured stock scan.
The current UI offers **Stock**, **Classic** and **Correlated**. The solver
resolves Stock through the profile's `grain.default_model`; explicit selections
override that choice. Profile defaults differ: for example, the current Portra
160 YAML selects correlated. Build configuration and request options still
matter. See [solver.cpp](../../cpp_engine/src/solver.cpp) and
[Portra 160](../../profiles/stocks/portra_160.yaml).

The older classic/legacy path uses the engine's seeded noise and profile-driven
grain response. The correlated option uses a two-scale positive spatial kernel
to correlate neighboring samples, then combines shared and less-correlated
color components through the existing grain machinery. This is not an AV1
decoder or a physical particle simulation. The historical
[correlated prototype](../film-look-development/correlated-grain-prototype.md)
describes its original research-only status; current source and stock defaults,
not that historical status statement, govern availability now.

## Response and controls

Profiles specify strength, size, chroma, family, layer correlation, tonal
response and texture-related parameters. Auto grain resolves an ISO/stock-based
starting point; manual mode exposes Strength, Size and Roughness. Actual grain
visibility depends on tone, underlying detail, stock settings, image scale and
viewing size. Analysis v2 does not automatically equate low image key or digital
capture ISO with a change in the film material grain.

## Preview and export

The source-referenced integration prepares seeded bounded fields in source
geometry and area-projects them to the preview, rather than normalizing a fresh
independent field at every preview size. Projection retains measured variances
for the grain model's mean compensation. Export and preview still need not be
pixel-identical: nonlinear response, resampling, geometry and encoding matter.
The detail loupe magnifies the live preview, not an independent full-resolution
export. Inspect exports at a known size and scale.

See [grain integration](../research/2026-11-24-grain-integration.md),
[grain model](../../cpp_engine/migration_docs/GRAIN_MODEL.md), and the
implementation in [renderer.cpp](../../cpp_engine/src/renderer.cpp) and
[session.cpp](../../cpp_engine/src/session.cpp). Historical performance and
visual qualification results are scoped to their specific builds and fixtures.
