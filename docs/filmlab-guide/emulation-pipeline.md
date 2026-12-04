# Emulation Pipeline

## Versions and ownership

The effect pipeline version and analysis version are separate switches. Native
requests with an empty effect version use `parity_v1`; the desktop asks for
`filmic_v4` and analysis v2. See the version dispatch and render stages in
[session.cpp](../../cpp_engine/src/session.cpp).

| Effect version | Role in current source |
| --- | --- |
| `parity_v1` | Compatibility path; uses the legacy halation/bloom path. |
| `filmic_v2` | Filmic material effects and source-based halation/bloom. |
| `filmic_v3` | Adds the subtractive density, hue saturation and color compression stages; Light panel is post-film. |
| `filmic_v4` | Characteristic-curve pipeline and later film-character behavior; desktop selection. |

These labels are not a chronological promise that all prior output will match
historical executables. The active code and request flags determine behavior.

## Current desktop flow

The following is a conceptual reading order; individual steps are conditional
on stock type, profile values, input type, build flags and user controls.

```text
decode/develop -> proxy analysis -> solver + stock + user controls -> render plan
-> pre-film adjustments and normalization
-> monochrome conversion when selected -> film tone (Push/Pull shapes the curve)
-> dye interaction -> color response/coupling -> subtractive density
-> hue saturation -> color compression -> optional stock/user character edits
-> Tonal cast -> acutance -> halation/bloom -> [Auto scan measurement] -> grain
-> Develop & Scan -> print/output adjustments -> encode
```

Scene-emitter halation may capture a source before normalization; bloom may use
a separate developed source. Some reference/research configurations apply
halation early, so the diagram does not imply one universal source or composite
point. Print and post-film operations are conditional. See [halation](halation.md)
and [grain](grain.md).

Film exposure, automatic scene placement and output brightness are distinct.
The stock owns authored tone and color behavior; output grading and optional
print response shape the final photograph. The desktop's raw input can pass
through a developed-input path, so a virtual film exposure adjustment is not
identical to changing the camera exposure of a film negative.

## Push/Pull and Tonal cast (film stage)

Push/Pull (`develop_push`, stops) is development time, so it acts on the film, not the
scan. The solver multiplies the characteristic curve's gamma (push +12% per stop, pull
−10%), shoulder hardness (±15%) and toe onset (∓8%), all about mid-grey, so midtone
brightness does not move. Grain strength (+25% per stop pushed, −12% pulled) and size
(±8%) scale the resolved grain; Auto grain still reports unpushed values. On colour
stocks, density (±8%) and the dye-layer mismatch (channel gamma divergence, the stock's
shadow/highlight Lab biases and its Tonal cast, ±30%) follow, and a push adds a little
yellow to the highlights. This follows Kodak's description of push/pull processing
(higher contrast and granularity, colour bias from red/green layer contrast mismatch);
the numbers are starting values for photographic review, not measurements. Code:
`development_push` in [curve_mapping.cpp](../../cpp_engine/src/curve_mapping.cpp).

Tonal cast (`crossover`) is the stock's authored shadow/highlight cast, scaled 0..2 and
modulated by exposure. `apply_stock_tonal_cast` applies it at the end of the film colour
stage, before halation, in preview, proxy and export, so Auto scan and Develop see it.
Colour grading keeps only Split toning and the wheels.

## Develop & Scan stage

Develop & Scan covers what development and scanning do to a finished negative or
slide. It runs after grain and before print, in both preview and export, and
only when a stock is selected. Its controls are named for the outcome:
- Contrast (`scan_punch`): scan contrast about mid-grey, like a paper grade.
- Highlights: held to open.
- Shadows: deep to open.
- Fade, with a fade colour.
- Color: thin to dense.
- Color character (`scan_palette`): golden to cool.
- Scan color (`scan_balance_*`): warmth and tint.

Colour follows tone (`scan_tone` in the code): Contrast scales chroma by its curve's
local slope (bounded 0.85..1.2); opened highlights thin toward white and held ones
regain up to 15%; deepened shadows keep c/L and opened shadows grow chroma by the square
root of their lightening. Color is dye density both ways: L moves by −0.35 × the chroma
change, so thinner colours lighten. Only Fade lifts black. Tone and Color leave neutrals
alone, and Scan color is a uniform OKLab a/b offset. Color character reuses the
film-character hue evaluator. Code: [`develop_scan.cpp`](../../cpp_engine/src/develop_scan.cpp).

Auto scan sets per-photo levels and a grey balance, like a lab operator setting
each frame. It measures the whole film frame before grain and before any crop, so
preview and export use the same baseline:
- Levels move 35% of the way toward the frame's darkest and brightest tones.
- The grey balance comes from mid-tone neutrals, keeps the chosen white balance,
  and is capped. The preview reports it (`scan_auto_balance`, in Scan color units) so
  the pad can mark it; manual Scan color is an offset from it.
- A frame without neutrals gets no balance.

These are starting values, not measurements of any lab or scanner. With every
control neutral and Auto scan off, the stage is skipped and renders are
unchanged. Design: [develop-and-scan spec](../superpowers/specs/2026-12-04-develop-and-scan-design.md).

## Preview, export and compatibility

Preview uses reduced image data and can project a source-referenced grain field;
export processes at export geometry. Their plans and stage intent are related,
but nonlinear processing, decode resolution, spatial effects, resampling and
encoding can cause differences. The dye-contamination stage was added to export
to address one documented mismatch; that does not establish universal parity.
See the [develop specification's investigation](../film-look-development/develop-panel-spec.md).

Saved edits retain their versioned control data, but a renderer or stock update
can alter the appearance of an old edit. Do not promise historical pixel
identity without testing the exact build, profile, input and output settings.
The separate scene-to-film research renderer is not the desktop pipeline.
