# Kodak Portra 800: Film Character Guide

Date: 2026-12-03. Status: **research and authored review targets; no renderer or profile change**. Companion: [technical feature axes](portra-800-feature-axes.md). Earlier scene-referred work is preserved in the [color-character guide](../scene-to-film/portra800-color-character-guide.md), [parameter design](../scene-to-film/portra800-parameter-design-v3.md) and [experimental V3 profile](../scene-to-film/portra800-profile-v3.md). Those experiments are not the current FilmLab stock.

## Intent

Develop a convincing 35 mm Portra 800 photographic appearance: balanced but substantial color, believable skin across complexions, dark colors with body, fine-but-visible high-speed texture and a smooth bright end. Rich blues, reds and greens can coexist with delicate neutrals. The target is a complete picture, with color, contrast, exposure, grain and readout working together. It is an authored photographic interpretation, not a claim of simulated chemistry or a fixed mathematical description of every Portra scan.

Start with current, unexpired Kodak Professional Portra 800, normal C-41, daylight or flash, and a declared positive scan/print interpretation. Review tungsten and mixed light as separate conditions. Record format and output scale; 120 scans cannot define 35 mm grain size at the same screen dimensions. Input RAW is a camera's interpretation of the scene, not the original scene spectrum or a literal film exposure.

## Evidence And Provenance

**Manufacturer**: [Kodak E-4040, February 2016](https://kodakprofessional.com/sites/default/files/wysiwyg/pro/resources/e4040_portra_800.pdf) states balanced color saturation, very fine grain for a high-speed film, natural skin, extended underexposure latitude and low-light capability. It specifies daylight/flash EI 800, and conversion filters for photolamp and tungsten. It includes separate EI 800, push-one and push-two density curves and spectral sensitivity plots. The curves characterize a negative under stated conditions; they are not display RGB curves or measured FilmLab parameters. Kodak's comparative marketing claim does not establish a universal numeric shadow threshold.

**Photographic references**: online images are negative-plus-scan interpretations. Capture, processing, lab correction and subsequent editing influence their look. References below were located and their available descriptions checked; except for the previously documented Richard Photo Lab exposure strip, no claim is made that individual image pixels were inspected in this research pass. Use the actual linked photographs for the future visual review, rather than treating captions as measurements.

| Reference | Declared context | Review use / limits |
| --- | --- | --- |
| [Hamish Gill, 35mmc](https://www.35mmc.com/03/06/2019/kodak-portra-800-review/) | 35 mm, AG Photo Lab processing, Noritsu LS1100, author's Lightroom adjustments; daylight, indoor and some exposure variation. | Varying scenes, color and dark tones under one stated workflow. Gill explicitly reports a yellow-orange scanner tendency; do not attribute all warmth to film. Exact exposure and color targets are not controlled for every frame. |
| [Nicklaus Walter, Decaf Journal](https://www.decafjournal.com/kodak-portra-800-review/) | Credited Portra 800 photographs; Zeiss Ikon ZM and 50 mm lens; author reports metering at 400. | Use portraits, reds and mixed conditions as examples of this photographer's readout. The author describes strong reds and natural skin; do not infer a universal numerical red shift. |
| [ArtByPino labeled gallery](https://artbypino.com/blogs/analog-film-photography-blog/kodak-portra-800-film-sample-photos) | Labeled 120 Hasselblad photographs including bright green motorcycle, white chapel, neon sign and night portraits. | Inspect saturated greens, whites, colored light and portrait skin against a second workflow. Scan, exposure and editing specifics are not supplied; 120 grain is not the 35 mm reference. |
| [Blue Moon Camera sample gallery](https://bluemooncamera.com/museum/exhibit/285/kodak-portra-800--35mm) | Staff photographer Zeb Andrews; 35 mm, Minolta Maxxum 450si and 500 mm lens. | A documented 35 mm comparison set with different optics. Exposure and scan details require confirmation. |
| [Richard Photo Lab exposure strip](../scene-to-film/portra800-color-character-guide.md) | Previously reviewed in the linked project guide: an exposure series with red hair and blue fabric. | Prior visual observation: color remained substantial across several frames while skin was quieter. The scan is not a chemically isolated measurement. Follow the original guide's source register for attribution and current availability. |
| [Analog.Cafe review](https://www.analog.cafe/r/kodak-portra-800-film-review-pvm3/photos) | Published photographs and review of 35 mm/medium-format characteristics. | Reviewer reports visible 35 mm grain and shadow limitations despite broad latitude. Scan and presentation determine how visible grain is. |

The user-supplied Gold samples belong to a different stock and are not Portra references. Gather exact image URLs/photographer, ISO/exposure, lighting, processing, scan model, edit history and rights when available. A real photograph without a matched digital exposure can establish a plausible appearance range, not an exact hue-to-hue transform. Do not redistribute reference photos as app assets.

## User-Supplied Portra Reference Set

Seven photographs supplied in the conversation on 2026-12-03 were visually inspected at their displayed sizes. Their exact source, photographer, exposure, processing and scan settings have not been supplied; treat them as **user-attributed Portra 800 scan appearances**, not controlled measurements. Images 6 and 7 were resized for display. Grain size and strength cannot be compared quantitatively between them and the smaller examples.

| Image | Visible appearance | Practical review target |
| --- | --- | --- |
| 1. Indoor portrait, man in mustard shirt | Warm orange skin and yellow-brown shirt coexist with deep facial hair and a cooler blue-green wall. Texture is visible; the face retains highlights and modeling. | Permit substantial warmth under warm indoor light while keeping a distinct cooler background. Review brown/orange separation, skin highlight rolloff and dark-detail texture; do not impose warmth on all portraits. |
| 2. Wet street at night | Deep shadows, yellow-orange lamps and reflections, with greenish storefront light and red tail lights. Warm light is strong yet concentrated around illuminated surfaces; no large uniform red rings are apparent at this scale. | Preserve amber/green/red separation and dark anchors. Test highlight response and restrained halation without globally warming the dark scene. |
| 3. Brick building and blue-green door | Rich orange-red bricks, pale walls, faded cyan-green door and a saturated green gate remain distinct. Light plaster is bright and dark crevices have contrast; the palette is not uniformly pastel. | Preserve red/orange body, cyan/green distinction and neutral highlights. Compare hue displacement, saturation and lightness independently rather than simply increasing global color. |
| 4. Outdoor portrait, child with red hat | Bright pale background, vivid red accents, warm complexion and a muted olive-gray coat with visible folds. Shadows under the bench are deep. | Keep red accents substantial alongside quiet skin and muted fabric; allow gentle highlights and real dark tones. Apply color behavior by hue, not semantic subject. |
| 5. Backlit field | Yellow-green grass and warm backlight coexist with a darker foreground and near-neutral bright subject. Some haze or flare reduces background contrast. | Preserve green and warm-light separation through a soft bright transition; do not attribute the entire haze to film emulsion or add global bloom automatically. |
| 6. Twilight highway over water | Purple-blue sky and deep water coexist with red light trails and bright near-white road lighting. There is strong contrast; several brightest areas approach display white. | Retain the scene's blue/purple, green and red identities and substantial shadows. Avoid assuming a universally warm night cast or demanding highlight texture where the reference itself is near white. |
| 7. Moon and power lines at twilight | Violet/blue and pink sky above a deep cool-green foreground, with visible fine texture in the broad sky. | Maintain smooth hue transitions and dark foreground; inspect grain at equivalent source/output scales and check for banding or blotchy noise. Do not assign the sky hue to a stock crossover without a scene reference. |

**Synthesis for candidate design:** maintain flexible but substantial color and contrast. Warm indoor lighting and cooler twilight should remain different; saturated red, cyan and green should survive next to softer neutrals. Highlights should roll smoothly where source information exists, and grain should be visible without an identical strength at every display scale. The images support a range of appearances rather than a single blanket cast, exact hue-shift curve or uniquely identified scan balance.

## Overall Tonal Character

**Authored target:** moderate, deliberate midtone contrast with soft transitions, credible blacks and retained colored midtone depth. A portrait-oriented negative need not have flat blacks or universally low contrast. Tonal compression should make bright transitions gradual without covering the image with gray. The darkest parts may close where the photographed scene or selected print calls for it; preserve useful shadow differentiation when exposure supports it.

- **Toe:** smoothly compress low exposure; do not universally lift blacks or force detail from underexposed RAW. Kodak's latitude claim is not proof that information is recoverable in every shadow or scan.
- **Midtones:** preserve dimensional faces, fabric, foliage and colored objects. Perceived density involves both chroma and lightness; saturation alone is insufficient.
- **Shoulder:** compress high brightness progressively. A bright white can remain white, while textured bright fabric and sky transition smoothly when the input contains information. Avoid blanket gray-white ceilings and automatic bleaching of color.
- **Microcontrast / detail:** evaluate local structure at equal scale. Lens, focus, negative, scanning, sharpening and downsampling contribute; do not equate one clarity slider with a measured film property or add arbitrary blur.

## Color Families

The following are **starting hypotheses and visual targets**, not Kodak-published measured displacements. Report hue, chroma and lightness separately and compare the same subject across exposure.

| Family | Target and failure to avoid |
| --- | --- |
| Red | Visible red body and separation in fabric, signage and flowers; allow vivid reds where the scene warrants. Avoid gray-pink wash, uniform orange rotation and hard neon clipping. |
| Orange and complexion | Credible warmth and tonal variation across complexions, with highlight and shadow detail appropriate to the light. Preserve natural pink/peach/brown differences; avoid forcing every face yellow, orange or magenta. Apply the same color response to similarly colored non-skin objects. |
| Yellow | Warm sunlit yellows and gentle cream highlights can coexist with clean white. Retain a distinction between yellow, orange and pale neutral instead of a global beige veil. |
| Green | Differentiate foliage, yellow-green and deep cool green. A restrained olive appearance can arise from the scene or scan; a universal olive shift is unproven. Bright greens may remain colorful. |
| Cyan | Preserve clean water, cool signage and cyan textiles with usable density. Compression should restrain extremes smoothly without turning all cyan steel-gray. |
| Blue | Keep blue fabric, water and sky substantial where present; a blue can become lighter or deeper without its hue being forced toward teal. A fixed cyan shift has not been measured. |
| Magenta / purple | Maintain distinction from red and blue in flowers, clothing and mixed light. Avoid an invented universal magenta cast or gamut-clipped purple. |
| Neutral / white | Keep a range from cool shade to warm illumination. Relative neutral drift across exposure is a separate question from the hue of colored materials. |

## Compression, Density And Crossover

Distinguish saturation reduction, high-chroma compression, convergence of neighboring hues, hue shift and output gamut mapping. A pleasing palette may be cohesive and still preserve meaningful separation. Test neighboring red/orange, green/yellow-green and cyan/blue pairs; avoid equating a lower global saturation with film-like compression.

**Color density** here means the displayed impression of weight and depth, investigated through lightness and chroma together. It is not measured dye density. A deeper blue should not automatically become black or neon; bright red should retain body without clipping skin-like hues.

**Cast** is a neutral-axis displacement relative to a declared white reference. **Crossover** is a change in that displacement across exposure; colored hue response across exposure is a related but separate behavior. Do not infer a fixed cyan-shadow / orange-highlight law from individually edited scans. Kodak describes natural skin and good mixed-light reproduction; it does not specify a universal cool-magenta-shadow cast. The current profile comment calling that a signature is an unsupported authored assumption.

Warm light, scanner balance, film response and the display may all contribute to a warm image. Global white balance should be distinct from stock response. Histograms may inform explicit assistance but must not silently retune the stock's palette per photo; semantic skin or object masks are unnecessary.

## Exposure And Lighting

Evaluate as-shot baseline, film EV -1/0/+1 and, where useful, +2; retain fixed output and an independently labeled output-balanced comparison. Extra film exposure, push/pull development and post-film brightness are different operations. FilmLab's EV on a developed RAW is a software control, not a matched optical exposure of Portra 800. Do not convert Kodak's sensitometric latitude into an unconditional output-stop promise.

- **Underexposure:** Kodak emphasizes tolerance, but underexposed shadows can still lose color, detail and signal-to-grain ratio. Inspect dark skin, clothing, foliage and night scenes rather than automatically brightening everything.
- **At box speed:** preserve color separation and normal scene contrast in both portrait and general scenes. Compare multiple illumination conditions.
- **Overexposure:** bright areas may soften and shifts may appear after scanning; maintain coherent red, blue and skin behavior and distinguish output-brightness choices. Do not assume +1 must be pastel or visually identical to 0.
- **Tungsten / mixed light:** this is daylight-balanced material. Unfiltered warm lamps can appear warm and different lamp spectra can diverge; a camera WB value does not recover the illuminant spectrum. No blanket teal/orange or automatic green night grade.
- **Push:** Kodak publishes separate push curves. Do not rename film exposure as development or fabricate push behavior from a brightness control.

## Grain, Halation And Bloom

Portra 800 is a high-speed film Kodak describes as very fine-grained; visible texture depends on format, exposure, scan, sharpening and display scale. Photographers' reports differ: Gill did not find grain objectionable in his workflow, while Walter describes noticeable 35 mm texture. Both can be true. Target fine, irregular, correlated texture with enough presence to be visible at a declared 35 mm output scale; avoid colored digital speckles, large cloudy blobs and grain that removes facial detail. Evaluate shadows, midtones and highlights independently at fit, 100% and export. Do not make grain invisible in low light merely because the image is dark, or prescribe a specific density curve without measurements.

Halation and bloom are distinct: evaluate small bright sources, backlit edges and diffuse bright areas with each effect separately on/off. Portra 800 references do not establish CineStill-style strong red rings or an exact halation kernel. Use restrained, adjustable light effects until appropriately controlled evidence exists. Lens flare and scanning artifacts are separate from stock defaults.

## FilmLab Starting Audit

The current `profiles/stocks/portra_800.yaml` is the shipping renderer's authored V1 foundation, not the old scene-referred V3 research profile. It declares gamma 1.20, saturation boost 1.15, highlight desaturation 0.64, cyan/blue highlight compression 0.42, density 0.56, compression crosstalk 0.28, grain strength 0.34/size 0.48, and halation strength 0.14. These interacting settings do not by themselves predict the result. Its comments describe cool-magenta shadows and a particularly punchy/raised-black curve; those claims require evidence rather than automatic acceptance. Determine active consumers, exposure-zone ownership, user controls, stock grain selection, stage order and preview/export behavior before changing values.

Review multiple faces and skin tones, red/orange clothing, colorful flowers, foliage/sky, cyan water, neutral interiors and mixed-light night. For each photograph explicitly assess toe, midtone contrast, shoulder, hue-family displacement, saturation, lightness/depth, separation/compression, neutral cast/crossover and grain/light. Compare against its own baseline and identified real-film examples; explain the specific departure and intended correction. Do not copy Gold, Superia or CineStill behavior.

## Decision Gate

First reproduce the current app stock across the varied corpus at declared settings and isolate its stages. Then author one Portra-specific candidate using existing shared controls, iterate from specific visual problems, and review fixed-output plus independently labeled output-balanced exposure comparisons. Review full-resolution grain and light effects, controls, preview/export, other-stock regressions and existing-edit impact before promotion. Two failed attempts at the same issue trigger reassessment. Current unknowns include quantitative hue/exposure trajectories, neutral crossover, a 35 mm grain power spectrum and matched RAW/film scans under consistent illumination and readout.
