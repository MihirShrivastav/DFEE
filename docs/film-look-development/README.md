# Film Look Development

This folder is the plain-English work plan for making convincing film looks.
Older research and technical evidence remain in [scene-to-film](../scene-to-film/README.md).
We will not copy all that history here or start another parallel engine.

## What We Are Making

The goal is a photograph that plausibly looks as if it was taken with a film SLR
loaded with the chosen stock, then developed and printed or scanned well.
It is not a slightly altered digital photograph, and it is not a laboratory
simulation of every chemical reaction.

Treat the technical RAW as our best available description of the incoming light.
It is not literally that light: the sensor, white balance, camera conversion and
clipping have already limited what we know. Film cannot recover missing detail.
The no-film preview is a diagnostic, not an appearance we must preserve.

The stock must establish the picture's contrast, depth, color palette and how
these change with exposure. Printing/scanning and the final display also affect
the result, so we must declare those assumptions instead of calling everything
film chemistry. We are not adding arbitrary lens blur or defects to imply an SLR.

## Rules That Prevent Circular Work

- Keep one current, complete definition of each candidate look. Do not construct
  the next look by piling patches onto ten earlier experiments.
- Keep past accepted outputs available for comparison. Document appearance
  changes before release: existing saved edits will adopt approved upgrades.
- Name the visible problem, the suspected cause and the expected improvement
  before changing anything. Check the stage responsible, not random sliders.
- Each round answers one question. Review photographs before running broad tests.
- A better numerical score or independent review score is not proof of film
  accuracy. User review and varied photographs matter; no endless score chasing.
- Use incoming-light analysis to make the response predictable. Do not quietly
  change the stock because a picture contains more green, skin-like colors or sky.
- If two focused attempts fail to improve the stated problem, stop, record what
  failed and reassess the cause. Do not compensate with stronger unrelated effects.
- Grain, glow and sharpening cannot rescue weak tone or color. Work on those only
  after the underlying look is convincing.

## Current Work

[Controls guide](controls-guide.md) explains the current desktop inspector and
practical editing workflows.
[Stock character map](stock-character-map.md) organizes all 33 stocks by
observable tone, color, exposure, texture and light behavior. Its initial
positions are provisional research prompts, not manufacturer measurements or
automatic profile inheritance.
[Technical character axes](stock-character-axes-v1.md) define the probe
coordinates, units, comparison conditions and evidence needed to populate it.
[Character measurements 01](stock-character-measurements-01.md) records the
first measured Superia and K64 neutral and color response samples.
[CineStill 800T character guide](cinestill-800t-character-guide.md) documents
the stock's lighting, color, tone, grain and halation targets and the initial
measurements of FilmLab's existing profile.
[800T halation research](halation-research-800t.md) compares established
approaches, traces the current renderer and defines the candidate review gates.
[Kodak Gold 200 character guide](kodak-gold-200-character-guide.md) describes
its tone, color families, exposure-dependent cast, grain and reference photos.
[V2 stock colour profiles](v2-stock-color-profiles.md) records the authored
per-family hue, saturation and depth of the seven other V2 colour stocks, the
evidence behind them and their measured effect.
[UltraMax 400 character guide](ultramax-400-character-guide.md) and
[Vision3 250D character guide](vision3-250d-character-guide.md) record the
research, feature-axes targets, profile changes and measured result of their V2
upgrade; the [Portra 400 character guide](portra-400-character-guide.md) does
the same for Portra 400's full V2 retune, and the
[ColorPlus 200 character guide](colorplus-200-character-guide.md) for ColorPlus
200, including Dehancer's controlled exposure test, and the
[Ektar 100 character guide](ektar-100-character-guide.md) for Ektar 100,
including its E-4046 curve and grain, and the
[Pro 400H character guide](pro-400h-character-guide.md) for Fujifilm Pro 400H,
including its AF3-176E data and gallery statistics, and the
[Vision3 500T character guide](vision3-500t-character-guide.md) for Vision3
500T, including its H-1-5219 data and the removal of its teal-orange grade, and
the [Fuji Eterna 250D character guide](fuji-eterna-250d-character-guide.md) for
Eterna 250D, including its Fujifilm 8563 data and Flickr gallery statistics, and
the [CineStill 400D character guide](cinestill-400d-character-guide.md) for
CineStill 400D, including CineStill's claims, six reviews and gallery statistics.
[Kodak 2383 print guide](kodak-2383-print-guide.md) explains the density print
model, its default warm timing, the measurements and what is not established;
[2383 print data](kodak-2383-print-data.md) records where its curves come from.
[Gold 200 feature axes](gold-200-feature-axes.md) defines the corresponding
measurements, uncertainties and review sequence for the existing renderer.
[Gold 200 first V2 review](gold-200-v2-review-01.md) records the isolated
candidate, photo findings, and the remaining exposure and grain gates.
[Portra 800 character guide](portra-800-character-guide.md) documents its
tonal, color-family, exposure, grain and light targets with reference sources.
[Portra 800 feature axes](portra-800-feature-axes.md) specifies how those
behaviors will be measured and reviewed before profile changes.

[Develop panel specification](develop-panel-spec.md) defines the proposed
film-first controls, visual palette and crossover interactions, compatibility
rules, current capability gaps and staged delivery gates. It is documentation
only; it does not authorize a renderer or desktop behavior change by itself.

[Superia review brief](superia-review-brief.md) defines the stock-specific
criteria and evidence limits for photographic feedback; comparisons alone are
not a stock-character verdict.

[Correlated grain prototype](correlated-grain-prototype.md) explains the
research-only grain structure, reproduction commands and remaining checks.

[Astia and Superia independent checks](astia-superia-isolation-01.md) record
the latest stage isolation, Astia research candidate and Superia v2-mode baseline.
The stocks share the analysis contract but never inherit one another's look.

[Analysis-to-emulation contract](analysis-emulation-contract-v1.md) defines the
proposed handoff to the existing FilmLab renderer, its current limitations and
the migration tests. [Astia 100F](astia-100f-behavior.md) records manufacturer
evidence, look targets, current-profile risks and the first stock review plan.
These are review documents, not a released rendering change.

**Done:** traced the current v2 consumers; compared Astia stages on a portrait
and daylight flower; documented the contract and Astia research.

**Open:** verify exact desktop input color/exposure domains and adapter behavior;
isolate Astia tone and color operators; validate controls, different inputs and
preview/export; then visually review the upgraded stock. Grain remains under
review and halation and other slide/monochrome stocks remain separate work.

**Latest implementation:** shared v2 local exposure handoff is in place for
color response and crossover. Existing portrait stage outputs matched byte for
byte; this does not establish all-stock compatibility. Richer color, reliability
and geometry provenance are not yet connected. No Astia look change has been
made: the color stage visibly reduces pink fabric/background and skin warmth,
but its individual operators still need isolation before choosing a correction.
Portra 400 and HP5 Plus stage-comparison smoke renders completed at both analysis
versions (`test-outputs/contract-negative-20261130` and
`test-outputs/contract-mono-20261130`); these are not before/after visual
regressions. Analysis, native core and session tests passed; the native core RAW
fixture test was skipped because `DFEE_TEST_RAW` was not set.

**Astia stage follow-up:** additional diagnostic checkpoints separate density,
hue/saturation and compression. At v2 defaults, mean absolute JPEG code-value
changes from color to density were 14.718/255 for the portrait and 8.477/255
for the flower. These are not perceptual scores or proof of a defect. A 50%
Color Density control probe made the images lighter; the flower still appears
restrained. This control changes both density and compression, so the probe does
not isolate density and is not an accepted stock correction. Compare:

- Portrait: `test-outputs/astia-isolate-portrait-20261130/v2/40_final.jpg`
  and `test-outputs/astia-density50-portrait-20261130/v2/40_final.jpg`.
- Flower: `test-outputs/astia-isolate-flower-20261130/v2/40_final.jpg`
  and `test-outputs/astia-density50-flower-20261130/v2/40_final.jpg`.

All use the same active build and defaults except the named density control;
grain and halation were requested off. Next isolate density and compression
independently, and separate the operations inside the color-response stage.
Then assess portrait, foliage/sky and difficult shadows against real film before
changing the stock profile. No defaults or stock parameters changed in this pass.

**Next gate:** review this contract, then implement its first Astia consumer and
produce a small set of controlled comparisons. No stock/default changes are
authorized by these documents alone. Two unsuccessful focused attempts to solve
the same stated issue trigger a stop and root-cause reassessment.

[Grain visibility](grain-visibility-01.md) records the current FilmLab comparison,
the retained-scale adjustment, review crops and the remaining preview limitation.
[Cast and grain investigation](cast-grain-investigation-01.md) records why that
adjustment did not satisfy the user, the v1/v2 color comparison and next gates.

Prior work on [Gold 200](gold200-plan.md) remains available. Its source audit and external references
are in [the technical review](../scene-to-film/gold200-look-ownership-review-01.md).
The current Gold candidate is a comparison point, not the target appearance.
