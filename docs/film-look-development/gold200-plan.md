# Gold 200 Work Plan

Updated: 2026-11-30. Working branch: `scene-analysis-v2`.

## The Picture We Want

Lively, warm daylight photographs with rich colors, convincing shadow depth and
bright highlights that retain gentle separation. Warm flowers should look golden
and richly colored rather than pink and pale. Foliage should have weight and
separation rather than a yellow veil. Skin must remain believable. Blues must
remain distinct from greens. These are appearance goals, not universal measured
properties of every Gold scan.

The FilmLab flower example is a useful direction for warm/cool separation and
color depth, not a target to copy pixel for pixel. Avoid copying its blocked dark
areas or exaggerating green-blue shadows. FilmLab settings are not yet matched.

## Steps And Exit Conditions

| Step | What we will do | How we decide it is done |
| --- | --- | --- |
| 1. Clean foundation | Put the complete current experimental Gold look in one place, with no chain of old versions controlling it. Do not change its appearance during this cleanup. | Same complete profile fingerprint and representative stage outputs; older versions and defaults unchanged. |
| 2. Establish tone | Design the shadow depth, middle contrast and highlight falloff together, through the fixed viewing transform. Remove inherited lift only where the finished response calls for it. | Flowers, camper and portrait have convincing depth without crushed shadows or chalky highlights. Neutral/colored ramps remain smooth. |
| 3. Establish color depth | Check whether existing controls can make rich colors denser while keeping pale colors luminous. If not, add one explicitly reviewed chroma-dependent depth control, learning from FilmLab. | Strong reds, greens and blues gain weight without making skin or pale petals muddy. No new solver or blanket saturation boost. |
| 4. Establish Gold palette | Coordinate golden warmth, color-family shifts, compression and exposure-dependent casts on that tone/depth foundation. | All three photos feel like one stock, without an amber overlay or a cyan-shadow filter. |
| 5. Check unfamiliar scenes | Use boat/daylight and night holdouts, then nearby exposure settings. Keep one stock definition for all of them. | The look survives different subjects and exposures; failures are explained rather than patched per photo. |
| 6. Finish and decide | Check existing grain, weak halation/bloom and detail treatment, then relevant regressions. | User accepts the overall look and no material artifacts remain. Only then consider changing the default or integrating into the app. |

Each photographic round starts with at most three scenes and two relevant arms.
Decode each RAW once when the existing runner supports shared variants. Use small
previews and useful crops, not bulk exports. Keep explicit exposure settings; no
automatic brightness matching that hides a tone problem. If an exposure sweep is
needed, say why and keep it to the scenes relevant to that decision.

## What Analysis Will Do

- Local exposure tells the stock where a sample falls on its response.
- Local hue and color strength allow pale, rich and nearly neutral colors to
  respond differently without selecting objects by name.
- Hue reliability prevents unstable adjustments near gray; it is not proof that
  the camera captured the color correctly.
- Whole-image summaries show what we have tested and where evidence is missing.
  They do not silently invent a different Gold profile for each photograph.
- Spatial measurements may later help grain and detail. Clipped-highlight
  warnings remain warnings unless genuine per-pixel evidence supports more.

## Progress And Decisions

- Source audit complete: the new path has real curves and color controls, but
  inherited lift, hue-only depth and strong cast protection can work against the
  intended look. ACES also contributes tone/color; it is held fixed first.
- Step 1 complete: v10's combined look now has one complete definition in
  `cpp_engine/include/dfee/research_gold200.hpp`, rather than deriving its settings
  through v1-v9. Historical comparison arms remain available, and the default
  remains v7. No other stock or engine operator was changed.
- Verified: the full v10 profile fingerprint is unchanged, all stage traces match
  the historical construction exactly for seven representative samples at -2/0/+2
  EV, and independent stage replay passes. Samples include black, neutral, colors,
  negative coordinates and values above white. Default Gold, Portra, K64 and Gold
  finish fingerprints remain unchanged. Three focused tests pass; both affected
  research tools build. No photo renders were needed for this no-look-change step.
- The current protected cast, tone and palette remain a comparison point. This
  cleanup does not approve them as the final Gold character.
- Steps 2-6 pending. No visual improvement or final stock acceptance claimed.

## Open Questions

Can the existing depth control meet the target without a new primitive? How much
of the pale appearance comes from the tone curve versus color treatment? Are
Gold's warm color movements represented separately enough from neutral casts?
Can one response work across skin, foliage, painted objects and night lighting?
Answer those in order; do not reopen the RAW decoder or replace the view without
specific evidence.

## Reproduce The Cleanup Check

From the repository root in PowerShell:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_character_cast_reference dfee_float_raw_reference --parallel 2 -- /v:q
& $py -m unittest tests.test_gold200_reference.Gold200V2Tests.test_consolidated_v10_preserves_profile_and_stage_behavior tests.test_gold200_reference.Gold200V2Tests.test_selected_offline_profile_is_complete_native_v7 tests.test_gold200_reference.Gold200Tests.test_finish_is_independent_and_existing_stocks_stay_pinned
```
