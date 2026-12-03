# Image Analysis

## Scope and data flow

The native desktop analyzes an input-derived proxy and constructs a
`SolverInput`, tonal `ZoneMasks` and `SpatialMasks`. The solver combines these
with the selected stock and user controls into a render plan; local masks and
exposure information are also passed to rendering. Analysis is not itself the
film look, and its output is not a semantic description of image objects.

```text
RAW / rendered input -> decode and working image -> analysis proxy
  -> global tonal/color/spatial summaries + local masks
  -> solver + stock + user edits -> render plan -> renderer
```

RAW development, color characterization and white balance belong to the input
path. A developed RAW or TIFF is not untouched scene radiance. Descriptions of
clipping in working RGB are not sensor clipping measurements. See
[session.cpp](../../cpp_engine/src/session.cpp),
[analyzer.hpp](../../cpp_engine/include/dfee/analyzer.hpp) and
[solver.cpp](../../cpp_engine/src/solver.cpp).

## Legacy behavior: version 1

Version 1 remains the compatibility default for native requests. It uses the
legacy scene-relative zonal masks and scene-derived adaptation behavior in the
render plan. Scene statistics can influence placement and material parameters;
the exact effect depends on selected pipeline, stock and controls. This is not
an unversioned snapshot of an old executable: it is the v1 mode in the current
source tree.

## Desktop behavior: version 2

The desktop explicitly requests analysis version 2 with `filmic_v4`. Its
material color and crossover consumers use a cached local log-exposure plane,
referenced to 0.18, instead of scene-relative seven-zone masks. Interpolated
shadow/midtone/highlight memberships cover exposure tails. Local exposure and
the actual placement offset select a position in a fixed stock response.

- As shot contributes no automatic scene placement; Auto balanced is an
  explicit metering decision using broad-region evidence.
- Global image key and occupied range do not silently retune the stock's
  toe/shoulder or highlight desaturation in this mode.
- Film exposure is applied once before film response. Digital capture ISO and
  low image key do not automatically modify material grain in v2.
- The old `adaptive` setting no longer changes stock chemistry in this mode.
  Unsupported analysis versions fail rather than silently falling back.

This behavior is independent of the report schema version. The report adds
measurement provenance, log-exposure percentiles, relative OKLab chroma and a
joint exposure/hue/chroma occupancy distribution. Bright-component and texture
measurements are evidence, not reliable classifications of lamps or noise.
Details, units, thresholds and historical tests are in the
[v2 contract](../research/scene-analysis-v2-contract.md).

## Separate research analysis

The `SceneInput`/`SceneAnalysis` implementation uses a declared technical linear
ProPhoto/D50 path, local exposure and OKLab color measurements, a proxy grid,
and streamed local samples. It validates image identity and geometry. The
desktop does not consume the entire research `SceneAnalysis` object; numbers
from these different paths must not be substituted without a defined adapter.
The intended broader handoff in the [analysis/emulation contract](../film-look-development/analysis-emulation-contract-v1.md)
is a proposal except where it explicitly identifies implemented slices.

## Validation boundaries

Proxy resolution, crop, orientation, input development and clipping affect the
measurements. V1/v2 comparisons need the same source and settings, with the
selected renderer and placement recorded. Local exposure invariance and
preview/export tests help establish implementation behavior; they do not prove
film-stock calibration or recover the illuminant spectrum.
