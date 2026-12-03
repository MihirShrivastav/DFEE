# Kodak Gold 200: Film Character Guide

Date: 2026-12-03. Status: **research and authored look targets; no profile change approved yet**.

## Goal and evidence

Create a convincing, well-scanned 35 mm Gold 200 photograph: colorful, warm where the light and tonal response call for it, with substantial midtone color, natural contrast, a forgiving highlight shoulder and visible fine texture. Bright colors should retain presence and distinct identity. A uniform yellow filter, lifted black floor or universal pastel wash would miss this goal.

The companion [technical feature axes](gold-200-feature-axes.md) turns this description into measurable questions. The earlier [Gold research](../scene-to-film/gold200-color-character-guide.md), [implementation](../scene-to-film/gold200-implementation-02.md), and [look-ownership review](../scene-to-film/gold200-look-ownership-review-01.md) contain useful experiments but describe an older research pipeline; they do not establish the current FilmLab profile as the target.

Evidence categories: **manufacturer** means Kodak's published product or test conditions; **observed** describes a particular image as presented; **reported** is a photographer's interpretation; **target** is our chosen look to test; **unknown** means unsupported by controlled measurements. None of the attached example photos has a matched digital capture, known exposure, lab balance, scanner profile or editing history. Their visible appearance is useful art direction, not a measured transform.

## What Kodak establishes

[Kodak E-7022, March 2022](https://business.kodakmoments.com/sites/default/files/files/products/E7022.pdf) describes a daylight/electronic-flash ISO 200 C-41 negative with saturated color, fine grain and high sharpness, and a nominal exposure latitude of two stops under to three stops over. It specifies correction filters for tungsten illumination. These statements do not specify a universal output hue, grain amplitude at a given screen size, or a digital curve. The bulletin's characteristic curves describe negative density under stated test conditions, not a positive display LUT. The 135 and 120 bases differ; do not assume their observed grain or halation is identical at equal screen size.

[Kodak's product catalogue](https://kodakprofessional.com/sites/default/files/files/resources/Kodak%20Catalogue%20-%20Final%20-%20High%20Res%20%28Print%29.pdf) also describes the 120 product in terms of warm, saturated color. The particular warmth of a finished negative is affected by illumination, negative inversion, scanner balance and printing.

## Reference photographs and what they show

The four photos supplied in this conversation are attributed by the user to Lomography's Gold collection. Exact individual page links, photographers, film generation and scan conditions are unavailable, so these are **user-supplied visual references**, not independently verified metadata. They should remain alongside the conversation rather than be copied into the repository.

| Reference | Direct observation | Design implication | What it cannot establish |
| --- | --- | --- | --- |
| Pool and ladder | Strong turquoise water, small bright reflections, warm-light concrete, dark cool ladder and a pronounced shadow; grain is visible in smooth areas. | Keep cyan saturation and dark anchors alongside warmth; preserve local color variation in water. | Actual pool color, precise cyan displacement, sensor-independent grain size. |
| Indoor kitchen portrait | Light skin and white clothing coexist with nearly neutral/cool appliances, dark clothing and green foliage; overall color is restrained without a uniform yellow veil. | Let neutral balance and color-family response vary independently; preserve skin and white detail across mixed tones. | Whether the light, scan or film caused the skin's warmth. |
| Night convenience store | Dense dark surroundings, dark blue sky, vivid green signage and yellow light coexist; localized warm and green illumination remains distinct. | Retain mixed-light separation and substantial blacks; do not paint the entire scene amber or suppress green. | Exact light spectra, exposure, push processing or the source of any apparent cast. |
| Person on bench | Pale blue sky, dark bench/clothing, saturated blue jeans, greens and warmly lit face/grass; firm directional contrast. | Preserve cool sky and blue color depth while warm sunlight remains visible; use a meaningful tonal range. | Quantitative Gold-specific blue, orange or shadow behavior. |

The [Lomography Gold 200 photo archive](https://www.lomography.com/films/871920737-kodak-gold-200-35mm/photos) provides many more tagged examples, including day and night. Treat tags and popularity as discovery aids; inspect each frame and record its photographer, stock identification, conditions, processing and edit provenance before relying on it. [The Darkroom's Gold page](https://thedarkroom.com/film/gold-200/) provides further lab examples and describes a warm, natural, medium-contrast rendition; it is a lab interpretation, not a controlled capture comparison.

[Ikigai's exposure sequence](https://ikigaifilmlab.com.au/bloghome/2018/6/27/kodak-gold-200-the-latitude-of-consumer-colour-negative-film) photographs one scene from -3 to +5 stops. The previous project guide records direct inspection of -2, 0, +2 and +4 scans: the nominal frame retains separate greens and earth colors, -2 changes shadow rendition, and +4 looks paler. The lab reports usable results from -2 through +3 and fading at +4; its scan balancing is not controlled in the published description. A [separate Frontier-scanned bracket](https://www.youtube.com/watch?v=vlBtNazxKPo) reports heavier shadow loss at -2 and a greenward change at +2. These are useful constraints on possible outcomes, not proof of an invariant green crossover curve.

## Overall tone

**Target:** a clearly present midtone contrast with color-bearing shadows and a gentle transition into highlights. Dark areas may be deep when the scene calls for them; avoid an automatic faded black floor. Preserve texture in normally exposed highlights and allow strong speculars to approach white. A soft shoulder compresses brightness progressively, without flattening an entire sky or making bright objects uniformly gray. Do not equate negative-film exposure latitude with a fixed number of display stops or guarantee recovered clipped RAW data.

The toe should compress very dark values smoothly; underexposure can produce deeper, less separated shadows and more apparent texture, but should not automatically crush all subjects. Local contrast comes from scene, optics, film, scan and finishing; avoid calling a generic clarity filter a measured property of this stock.

## Color families: authored starting hypotheses

These are photographic targets for iteration, not measured universal shifts. Hue shifts, chroma and lightness are independently adjustable and must be judged across exposure and material.

| Family | Desired appearance and checks |
| --- | --- |
| Red | Substantial, lively red with room for warm red/orange variations; avoid thin salmon, brown collapse, clipping and indiscriminate neon. Compare red signs, fabric and flowers. |
| Orange / skin | Warm orange and peach can have density and vitality; preserve variation among complexions and light sources. Use the same hue response for all similarly colored material, with no semantic skin mask. Avoid making skin uniformly orange or gray. |
| Yellow | Sunlit yellow can be clear and rich, with separate yellow, cream and orange regions. Keep highlight chroma under control without turning yellow beige or white. |
| Green | Maintain separation of yellow-green, leaf green and cooler green. Allow earthy olive when supported by the scene; do not apply a global olive veil or erase vivid green signage. |
| Cyan / turquoise | Allow clean saturated turquoise water and cyan signage; manage intense colors with smooth compression while maintaining hue and internal contrast. Avoid gray/steel-blue substitution. |
| Blue | Preserve blue skies and blue clothing, including deeper blues; warm balance must not consume their saturation. Sky brightness varies with exposure and atmosphere. |
| Magenta / purple | Preserve distinctly colored flowers and lights while restraining extreme gamut excursions smoothly. No evidence here supports a fixed purple shift. |
| Neutrals / whites | Neutral references may lean warm or cool according to lighting and scan. Avoid a mandatory yellow coating on white, chrome and all bright areas. |

**Compression** is not just lower saturation: high-chroma response can bend, neighboring hues can converge, and colors can darken or lighten. Gold should retain clear differences between red/orange, blue/cyan and leaf/yellow-green while smoothly limiting outliers. Do not assume that distant colors merge by a global hue shift; optics, scale, scanning and local spatial mixing are separate questions.

## Cast, exposure and crossover

Treat three mechanisms separately: (1) global light/white balance, (2) neutral-axis color differences across exposure, and (3) hue-family responses across exposure. A color cast is present when the chosen reference neutrals are displaced; warm scene objects alone do not prove one. **Crossover** means neutral bias changes with exposure, not simply that the whole photograph is warmer.

**Authored test direction:** moderate warm body under declared daylight conditions, with freedom for cool shadows and blue/cyan objects to remain cool. Explore a gentle exposure-dependent neutral trajectory and separate hue-by-exposure changes. Its magnitude, direction and point of onset are unknown until controlled references exist; no automatic green shadows or fixed orange highlights. Sunny and overcast scenes need not have the same overall appearance. Tungsten lighting on daylight film can produce warm results, but a digital camera's white balance does not reveal the original spectrum; do not infer one or force a tungsten correction.

Compare -1/0/+1 film-exposure settings with fixed scene placement and fixed output controls. Brackets are FilmLab response experiments, not matched real-film camera exposures. Repeat with an output-brightness-only change to identify exposure and readout effects separately. Do not use extra exposure to hide an overly weak cast or to blow away color.

## Grain and light

Kodak describes fine grain; the supplied pool and bench examples show noticeable fine texture at their presented size. The look target is fine, irregular, locally varied 35 mm grain that is visible in smooth regions without cloudy blotches, repeating patterns, coarse color speckles or loss of important fine detail. Grain prominence depends on exposure, tonal density, enlargement, scan/sharpening and display scale. We do not know a Gold-specific tonal grain curve from these photographs. Evaluate grain off/on at fit and 100%, plus the same full-resolution export crop; avoid judging size from resized online images alone.

Gold's light effects should be investigated separately with daytime speculars, backlight and night practicals. No source reviewed here establishes a CineStill-like red ring as a Gold default. Do not add broad glow to compensate for weak color or shoulder behavior.

## Existing FilmLab profile: audit questions

The current `profiles/stocks/gold_200.yaml` contains `saturation_boost: 1.16`, `highlight_desaturation: 0.56`, `neon_compression: 0.72`, a warm highlight crossover, and `grain.strength: 0.25`. The active renderer combines multiple controls and stages; these values are authored engine settings, not measured Gold characteristics, and the numbers alone do not establish the resulting appearance. The previous offline Gold candidate and its cast work are separate from the shipping renderer.

Trace baseline, tone, color response, compression, crossover, print/readout, grain and light individually before modifying settings. In particular, check whether highlight desaturation and multiple compression stages jointly weaken turquoise, red or yellow, and whether white balance plus zonal bias stack warmth. Confirm actual stage ownership in code rather than assuming every YAML field is active.

## Review and decision gates

1. Record RAW/decoded input, white balance, scene placement, film exposure, print/readout and rendering version; use current Gold, no-film and material-off comparisons.
2. Review at least sunny water/sky, colorful red-yellow objects, outdoor foliage, portrait, shade, twilight and mixed-light night. Include both the user's references and additional identifiable film scans, without treating unmatched framing as pixel truth.
3. For each, report toe, midtone contrast, shoulder, red/orange/yellow/green/cyan/blue hue, saturation, lightness/density and separation, then neutral cast/crossover. Name the visual departure and the stage likely responsible.
4. Tune the overall tone and palette first; use exposure sweeps and hue/chroma probes to check continuity and color identity. Add grain and light after the base look is convincing.
5. Two unsuccessful focused attempts at one issue trigger a root-cause reassessment. Retain representative compact comparisons and record unresolved failures. No promotion or saved-edit appearance change is authorized by this document.

**Evidence gap:** matched digital and Gold exposures with known gray/color references, processing and consistent scan/readout would be needed for quantitative stock calibration. We can still author a useful Gold-inspired look through explicit, multi-scene visual review.
