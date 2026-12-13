# FilmLab Controls Guide

This guide describes the current desktop Develop inspector. Start with a film
stock, shape the image, then refine color and texture. The controls are creative
approximations, not a measured simulation of a particular negative, scanner or
development process. Results depend on the input image and the chosen stock.

> **Layout changed (2026-12-04).** The inspector is now a top block (film, Exposure,
> Temperature, Tint, Light character) and four tabs: Develop, Texture, Print and Tune.
> The slider meanings below still apply. Where things went:
> - Tone and Finish: Contrast, Brightness and Saturation are in Tune.
> - Film contrast, Highlight rolloff, Shadow lift, Color density, Color boost and the
>   highlight/shadow saturation controls appear in Tune > Earlier adjustments, and only
>   on photos that use them.
> - Starting points (Balanced/Rich/Soft) are replaced by Looks in Develop.
> - Grain & Light is now Texture. Threshold is called Reach and runs the other way.
>   Bloom Amount is called Glow.
> - Film color detail and grading open as rows in Tune.
>
> See [Application controls](../filmlab-guide/application-controls.md) for the new layout.

## A practical order

1. Choose a **Film** and decide on **Scene** placement.
2. Set **Film exposure**, then use **Brightness** to place the finished image.
3. Shape the tonal range in **Tone**; check the deepest shadows and brightest
   textured areas as well as the midtones.
4. Adjust **Color** globally, then use **Film color detail** only where needed.
5. Inspect grain and bright sources in **Grain & light**. Finish with output or
   print adjustments and any necessary **Fine-tune** corrections.
6. Compare the result with the original and check an export, particularly for
   fine grain and small light sources.

Open or collapse a section by clicking its header. An edited indicator marks a
section with adjustments. Its header reset restores that group's defaults; use
undo to reverse a reset or other edit. Some controls are shared between sections,
so resetting one group can also change the same value shown elsewhere.

## Film

Select a stock from the film card. **Strength** changes the strength of the
stock's authored *tone curve*, including its toe and shoulder. It is not an
overall blend of all film effects: turning it down does not independently turn
off color, grain, halation or bloom.

Stock selection gives you an authored starting look. A stock's response is not
a guarantee that every photograph will have the same cast or saturation.

## Exposure

- **Scene: As shot / Auto balanced** chooses how the scene is placed before the
  film response. As shot retains the input's exposure placement; Auto balanced
  applies a stock-aware starting placement.
- **Film exposure** changes the signal entering the film response in stops. It
  can change the relationship between shadows, highlights and color as well as
  overall brightness.
- **Brightness** adjusts the finished image without changing film exposure. It
  is the same value as Finish > Brightness.
- **Compare exposures** renders three previews at the current film exposure and
  approximately one stop either side, limited by the slider range. Click a
  preview to apply it. They are FilmLab render comparisons, not camera brackets
  or physical film exposure tests.

For a lighter portrait, try a small increase in film exposure first, then use
Brightness to control the overall output. Compare skin, colored clothing and
highlight detail: the two controls will not necessarily produce the same look.

## Tone

- **Contrast** changes finished-image contrast around the midtones. It is shared
  with Finish > Contrast.
- **Shadow detail** opens or deepens darker tones while largely retaining the
  black anchor. **Shadow depth** adjusts the darkest tones more directly.
- **Whites** adjusts the brightest output tones. **Highlight rolloff** changes
  how gently bright tones approach the top of the film response; a higher value
  produces a softer transition. Neither restores detail absent from the input.
- **Film contrast** adjusts the punch of the film tone response. Use it to shape
  the stock response; use Contrast for an additional finished-image adjustment.
- **Shadow lift** lifts or deepens the film's darkest response. Positive values
  can create a matte toe; reduce it for a firmer black anchor.
- **Preserve rendered tone** favors the input's developed tone at higher values;
  lower values let more of the film tone curve through. Its effect depends on
  the input and can interact with highlight rolloff and film contrast.

For a rich portrait without flattening the face, adjust Film contrast and
Contrast moderately, set Shadow depth for a firm black, then open Shadow detail
only enough to preserve hair and fabric folds. Review skin highlights separately.

## Color

### Starting points

**Balanced**, **Rich** and **Soft** are editable starting points, not separate
stocks or scanner profiles. They set the existing finished-image Contrast and
film Color boost controls to fixed combinations: Balanced `0 / 0`, Rich
`+20 / +20`, and Soft `-20 / -15`. Applying one replaces those two values, but
does not reset your other edits. Further adjustments can leave no starting point
selected. Use undo to return to the previous combination.

### Overall film color

- **Color density** scales the stock's film-color density response. The stock
  baseline is 100; the effect depends on the selected stock and photo.
- **Color boost** changes the film color response's intensity. It can also
  change apparent brightness and color separation; it is not the same control
  as output Saturation.
- **Crossover** scales the stock's existing exposure-dependent color response.
  At 100 it uses the authored baseline; 0 removes that contribution and higher
  values exaggerate it. The direction depends on the stock, not a universal
  cool-shadow/warm-highlight rule.
- **Highlight saturation** and **Shadow saturation** adjust color retention in
  their respective tonal regions. They are useful when bright colors bleach too
  much or dark colors become either muddy or excessively colorful.

### Film color detail

Select red, orange, yellow, green, cyan, blue or magenta, then choose **All** or
an individual **Shadow**, **Mid** or **High** zone. Adjust:

- **Hue** to shift the selected family toward neighboring hues.
- **Intensity** to change its color intensity.
- **Depth** to change its lightness/density character.

The selection affects a smooth range of neighboring colors throughout the
image, not a mask around one object. The tone-zone settings refine a part of
the response; they are separate from the All setting and transition gradually.

**Pick color** samples the rendered image and selects the nearest family. Use
it in single-image view, then click a clearly colored area. Very neutral,
extremely dark or nearly white samples can be rejected. The picker selects a
family; it does not isolate the sampled object. Older unsupported film-character
edits are preserved and cannot be modified through these controls.

### Neutral crossover and grading

**Neutral crossover** adjusts a stock-relative color offset for Shadows,
Midtones or Highlights. **Cool / warm** moves between blue and yellow;
**Green / magenta** moves between green and magenta. This affects the neutral
response and is distinct from adjusting the green or blue color families.

**Split toning** and the shadow/highlight tint swatches add a creative color
grade. **Temperature** and **Tint** adjust overall color balance. **Vibrance**
offers a more selective intensity adjustment; **Saturation** changes overall
output color intensity and is shared with Finish > Color intensity.

For deep burgundy clothing with gentle skin, first establish the exposure and
black anchor. Select the red family and adjust its Depth and Intensity while
watching folds; make a separate, restrained orange-family correction for skin.
Use neutral crossover only if the overall tonal color balance needs a shift.

## Grain & Light

**Show detail** opens a pannable crop of the current preview. Drag to inspect a
different area, or focus the view and use the arrow keys; hold Shift for larger
steps. It magnifies the preview, so use an export to judge final-resolution
grain and small halos.

### Grain

- **Model** selects Stock, Classic or Correlated grain. Stock follows the
  selected stock's configured model; the other options explicitly choose a
  model.
- **Match grain to film speed** resolves grain from the stock/ISO. Turn it off
  to manually adjust **Strength**, **Size** and **Roughness**. Strength controls
  visibility, Size particle scale, and Roughness the character of the texture.

Judge grain at a consistent display size, in both smooth midtones and shadows.
Strong sharpening can make grain look harsher; check the exported image too.

### Halation and bloom

**Halation strength** scales the stock's warm halo around bright edges.
**Threshold** controls the brightness required to activate it; **Saturation**
controls the halo's color intensity; **Color** shifts the halo toward red or
amber. A stock with little or no configured halation may still show little
effect. These are not controls for recovering light clipped in the source.

**Bloom amount** controls a separate, softer highlight glow. Use a night scene
with small bright lights to inspect halation, then a daylight image with bright
edges to ensure bloom or halos do not overwhelm ordinary subjects. Strong bloom
can make halation harder to distinguish; adjust them separately.

## Finish

**Brightness**, **Contrast** and **Color intensity** are finished-image
adjustments. They are shared respectively with Exposure > Brightness, Tone >
Contrast and Color > Saturation. **Color balance** is the global color-grading
wheel, also available in Fine-tune. Changing a shared control in either place
changes the same edit.

The **Print stock** menu optionally adds a print-material response; select None
for direct output. With a print stock selected, **Print strength** blends its
effect, **Color head: cyan/magenta/yellow** adjusts its color, **Print contrast**
shapes its tonal slope, and **Paper black** adjusts the lower print response.
These are creative print-inspired controls, not a physical scan or proof of a
particular lab process.

## Fine-tune

- **Highlights** and **Midtones** refine the corresponding finished-image
  regions. They cannot reconstruct missing clipped detail.
- **Texture**, **Clarity** and **Dehaze** change detail, local contrast and
  atmospheric contrast; **Sharpening** and **Sharpening mask** control edge
  enhancement and its restriction to edges.
- **Color mixer** provides eight output HSL bands with Hue, Saturation and
  Luminance modes. This is separate from the seven-family Film color detail
  controls and their exposure-zone adjustments.
- **Color grading** provides shadow, midtone, highlight and global wheels,
  luminance controls, Balance and Blending. Use these for a finishing grade;
  use Neutral crossover for stock-relative tonal color offsets.

## Spot removal

Press **Q** (or the bandage button, or Photo > Spot Removal) to clean sensor dust,
specks and small blemishes. Click on or near a speck: Film Lab finds it inside the
circle and fits the spot to it, so the circle does not need to be exact. Drag a ring
to move the spot, drag the dashed ring to move the patch it borrows from, and press
Delete to remove it. **[** and **]** make the selected spot, or the circle, smaller
or larger. Spots belong to the photo: they are removed before the film look, so grain
and halation fall on the cleaned image, and they stay on the same pixels when you
crop, straighten or rotate.

- **Heal** (the default) removes the speck and blends the fix into its surroundings.
  Faint dust is lifted away keeping the detail underneath; anything else is replaced
  with a nearby patch.
- **Clone** copies a nearby patch exactly, with no blending. Use it on hard edges
  and patterns.
- Press **/** to try another patch for the selected spot.
- **Feather** softens the edge of the repair. **Opacity** lets some of the original
  show through, for a fix that looks too clean.
- **Brush** paints over hairs, scratches and floaters: drag along the mark and the
  whole stroke is healed from one patch. Drag the stroke to move it, or its dashed
  copy to choose another patch.
- **Find dust** looks for dust in plain areas such as sky and adds a spot for each
  speck. Check the result: it can miss specks close together or on busy detail, and
  may mark a small feature that is not dust. Undo removes all of them at once.
- **Visualize** shows the photo as high-contrast outlines so faint dust stands out;
  **Threshold** shows fainter specks as it rises. It is a viewing aid only.
- Hold **Space** and drag to move around a zoomed photo.
- **Undo** and **Redo** on the strip (or **Ctrl+Z** and **Ctrl+Shift+Z**) step through
  your spot edits while the tool is open. **Done** (or Enter)
  keeps your spots as one History step; **Cancel** (or Esc) discards them.
- To reuse spots on another frame from the same roll, right-click its thumbnail and
  choose **Sync Spots to This Photo**. This replaces that photo's spots.

## Current limitations

Some controls may be unavailable for monochrome stocks or older film-character
edits. There is currently no measured film-response graph, physical negative
scanner simulation or push/pull development control. Preview and export can
differ with resolution, encoding and spatial effects; check the exported file
before making a final judgment. Stock defaults and user controls are creative
models, not proof of an exact match to a particular scan.
