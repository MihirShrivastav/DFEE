# Film Profile Design

## Design principles

Profiles are authored, versioned starting points for a photographic look. Treat
tone, color, crossover, density, saturation, grain and light effects as related
but independently testable axes. A stock's apparent warmth is not a blanket
color overlay: evaluate neutral response over exposure and colored subjects
separately. Avoid assuming that pale scans define the stock or that vivid scans
prove a particular negative response.

Use manufacturer technical material and a variety of credited film photographs
as evidence, recording exposure, lighting, format, development and scan details
when known. Unmatched scans include the scene, lens and scan/grade and cannot
uniquely identify film chemistry. Review varied skin, saturated fabrics,
foliage, water, neutral objects, highlights and mixed-light scenes; compare toe,
midtone separation, shoulder, hue-family shifts, chroma, density/lightness and
neutral crossover. Grain, bloom and halation do not substitute for tone and color.

## Technical structure

Camera stocks live in [`profiles/stocks`](../../profiles/stocks); print stocks
live in [`profiles/print_stocks`](../../profiles/print_stocks). The native
loader parses profile data into a stock model; the solver resolves profile
settings and user controls into a render plan; renderer stages consume that
plan. A YAML field is not evidence that every renderer version uses it in the
same way. Consult [profile.cpp](../../cpp_engine/src/profile.cpp),
[profile.hpp](../../cpp_engine/include/dfee/profile.hpp) and
[solver.cpp](../../cpp_engine/src/solver.cpp).

| Profile group | Purpose |
| --- | --- |
| `adaptation` | ISO and adaptation sensitivities, subject to active analysis behavior. |
| `tone_response` and `characteristic_curve` | Toe, midtone, shoulder, density and channel-dependent tonal response; applicability depends on renderer version. |
| `color_response`, `crossover`, `chroma_coupling` | Zonal color bias, exposure-dependent color and chroma behavior. |
| `hue_saturation_response`, `hue_chroma_gain`, `density`, `compression` | Hue-family color, saturation, density and compression behavior. |
| `dye_contamination` | Authored cross-channel interactions. |
| `color_character`, `authored_character` | Control sensitivities and optional authored character edit data. |
| `grain`, `halation` | Grain response/model and light-spread settings. |

For actual allowed fields and validation, use the loader and tests as the
authority. The older [profile contract](../../cpp_engine/migration_docs/STOCK_PROFILE_CONTRACT.md)
is useful background but predates some current features and version choices.
Never add an unused YAML leaf and assume it changes rendering; trace loader,
solver, renderer and tests. Profile strength controls the authored tone curve,
not an overall blend of all effects.

## Review and release

Declare the target lighting and look, change a bounded set of axes, and inspect
final renders across representative inputs against the baseline and references.
Use tone and color measurements alongside visual assessment; report matched and
unmatched evidence separately. Validate profile loading, stock switching,
preview/export, user controls, monochrome behavior and existing looks. Record
any appearance change to saved edits and retain historical reports without
silently replacing golden references.
