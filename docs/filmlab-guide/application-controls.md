# Application Control Reference

The complete photographer-facing descriptions and worked examples are in the
[FilmLab Controls Guide](../film-look-development/controls-guide.md). It covers
the current desktop inspector, including individual slider meanings, selection,
reset, the color picker, grain loupe and practical portrait workflow. That guide
is linked rather than duplicated so its details have one maintained source.

## Quick reference

The inspector has five tabs: Film, Develop, Texture, Print, Tune (spec
[2026-12-04 tablet inspector](../superpowers/specs/2026-12-04-tablet-inspector-design.md);
controls from [2026-12-04 Develop & Scan](../superpowers/specs/2026-12-04-develop-and-scan-design.md)).
The Film tab holds everything that acts **before** the film, so it changes how the
stock responds. Every slider is a bar with its name and value inside; colour sliders
read with a direction ("Warm 32"), and hovering a slider's name explains each
direction.

| Place | Controls |
| --- | --- |
| Film | Film card and stock picker, Strength, **Exposure** (`film_exposure_ev`), scene placement (As shot / Auto balanced), Compare, **Film sees** (RAW only: Neutral light sets Temperature and Tint to 0; Shooting light sets them so the film sees the recorded light against the stock's design light, e.g. tungsten on daylight film goes warm), **Temperature**, **Tint**. |
| Develop | Looks and Auto scan; Tone: Punch, Highlights, Shadows, Fade (its base colour row appears once Fade is above 0); Color: Color, Color character (`scan_palette`), Crossover, Scan color (a 2D pad; `scan_balance_*`). Needs a film; colour controls rest on B&W stocks. |
| Texture | Grain loupe, grain Model, Match film speed, Amount, Size, Character; Halation Strength, **Reach**, Color intensity, Color; **Glow**. |
| Print | Print stock picker (None by default), Strength, Contrast, Paper black, C/M/Y colour head. |
| Tune | Brightness, Contrast, Saturation; rows for Tone, Detail, Color mixer (with Vibrance), Color grading, Film color detail; Earlier adjustments. |

UI names that differ from the edit key: Exposure = `film_exposure_ev`, Brightness =
`exposure`, Reach = `halation_threshold` (shown as 100 − threshold, so right reaches
further), Glow = `bloom`, Amount/Size/Character = `grain_strength`/`grain_size`/
`grain_roughness`.

### Looks

A Look sets the visible Develop sliders only. Any later edit to one of them makes the
Look "Custom": no Look tile is ringed. Values are starting points for photographic review, not claims about a lab.

| Look | Sets |
| --- | --- |
| Neutral scan | all Develop sliders neutral |
| Lab rich | Punch +25, Color +20, Color character −15 |
| Airy | Exposure +1.3, Highlights +40, Punch −20, Color −10, Color character −15 |
| Faded print | Fade 45 (film base), Punch −15, Color −20 |
| Moody | Exposure −0.7, Shadows −40, Punch +15, Color +30, Color character +30, Crossover 130 |

A Look's exposure is an offset. Picking Airy after setting Exposure to +0.3 gives
+1.6, and going back to Neutral scan returns to +0.3 (clamped to ±3). Changing Exposure
by hand never turns a Look into "Custom". One undo step reverses a Look.

### Develop & Scan edit keys

- `scan_auto` (on for new edits; edits saved before it existed load with it off)
- `scan_punch`, `scan_highlights`, `scan_shadows` (−100..100)
- `scan_fade` (0..100) and `scan_fade_color` (stock, neutral, warm or cool)
- `scan_color`, `scan_palette`, `scan_balance_warmth`, `scan_balance_tint` (−100..100)
- `crossover` (0..200, 100 = the stock's own amount). It scales the stock's authored
  shadow/highlight colour split; the direction comes from the profile (most colour
  negatives are authored cool shadows / warm highlights, slides near zero). These
  values are hand-authored, not measured.

Auto scan neutralizes a cast in the scan but keeps the chosen Temperature / Tint and
the shooting light (Film sees), so a deliberate white balance is not undone.
The engine's `light_character` field remains for older callers; the app no longer
sets it (Film sees replaced it on 2026-12-04).

See the [pipeline page](emulation-pipeline.md#develop--scan-stage).

### Earlier adjustments

These controls left the main panel: `film_contrast`, `highlight_rolloff`, `shadow_lift`,
`film_color_density`, `emulsion_color_density`, `highlight_color_hold` and
`shadow_color_retention`. Old edits keep and apply them. Tune shows them under
**Earlier adjustments** only when the photo has a non-default value, with a reset. The
Balanced/Rich/Soft starting points are gone; they only ever set Contrast (now in Tune)
and Color boost (`emulsion_color_density`, now in Earlier adjustments).

The [FilmLab Controls Guide](../film-look-development/controls-guide.md) still
describes the section layout before the tabs. Its slider meanings still apply.

The current implementation is defined by the QML under
[`desktop/qml/v2/inspector`](../../desktop/qml/v2/inspector) and the
controller/solver. Proposed expanded response graphs, physical scanning and
push/pull development are not current controls.
