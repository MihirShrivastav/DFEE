# Application Control Reference

The complete photographer-facing descriptions and worked examples are in the
[FilmLab Controls Guide](../film-look-development/controls-guide.md). It covers
the current desktop inspector, including individual slider meanings, selection,
reset, the color picker, grain loupe and practical portrait workflow. That guide
is linked rather than duplicated so its details have one maintained source.

## Quick reference

| Section | Main purpose |
| --- | --- |
| Film | Select a stock and adjust its authored tone-curve strength. |
| Exposure | Choose scene placement, virtual film exposure, Light character (RAW only: how much of the recorded shooting light's color the film keeps) and output brightness; compare three film-exposure previews. |
| Tone | Adjust output contrast, shadow detail/depth and whites alongside film contrast, rolloff, shadow lift and rendered-tone preservation. |
| Color | Edit color density/boost, crossover and tonal saturation; select hue families and exposure zones; adjust neutral crossover, white balance and grading. |
| Grain & light | Choose grain model and auto/manual grain settings; adjust halation and bloom; inspect a preview-resolution crop. |
| Finish | Adjust output brightness, contrast, color intensity and balance; optionally select a print stock and adjust its response. |
| Fine-tune | Refine output tone, texture, clarity, dehaze, sharpness, HSL and color grading. |

Brightness, Contrast, output Saturation/Color intensity and the global color
wheel are shared edits when shown in more than one section; they are not
independent copies. Balanced/Rich/Soft replace specific Contrast and Color boost
values, not the whole edit. Section reset affects its control group, including
shared values. See the detailed guide for exceptions, ranges and limitations.

Develop & Scan controls exist in the engine and the controller, but the inspector
has no sliders for them yet; they arrive with the tabbed inspector. Their edit keys:
- `scan_auto`
- `scan_punch`, `scan_highlights`, `scan_shadows` (−100..100)
- `scan_fade` (0..100) and `scan_fade_color` (stock, neutral, warm or cool)
- `scan_color`, `scan_palette`, `scan_balance_warmth`, `scan_balance_tint` (−100..100)

Edits saved before these keys existed load with Auto scan off. See the
[pipeline page](emulation-pipeline.md#develop--scan-stage).

The current implementation is defined by the QML under
[`desktop/qml/v2/inspector`](../../desktop/qml/v2/inspector) and the
controller/solver. Proposed expanded response graphs, physical scanning and
push/pull development are not current controls.
