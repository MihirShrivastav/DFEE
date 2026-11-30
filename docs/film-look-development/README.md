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
- Keep past accepted outputs available for comparison; do not silently rewrite
  their definitions or change saved edits.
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

[Grain visibility](grain-visibility-01.md) records the current FilmLab comparison,
the retained-scale adjustment, review crops and the remaining preview limitation.
[Cast and grain investigation](cast-grain-investigation-01.md) records why that
adjustment did not satisfy the user, the v1/v2 color comparison and next gates.

Start with [Gold 200](gold200-plan.md). The source audit and external references
are in [the technical review](../scene-to-film/gold200-look-ownership-review-01.md).
The current Gold candidate is a comparison point, not the target appearance.
