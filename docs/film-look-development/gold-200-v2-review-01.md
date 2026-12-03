# Gold 200 V2: First Candidate Review

Date: 2026-12-03. Status: **experimental candidate; not enabled in FilmLab**.

## Question and approach

The [character guide](kodak-gold-200-character-guide.md) calls for saturated color, warm but nonuniform rendition and substantial shadows. Kodak describes Gold as saturated, fine-grained and daylight-balanced in [E-7022](https://business.kodakmoments.com/sites/default/files/files/products/E7022.pdf). The [Ikigai bracket](https://ikigaifilmlab.com.au/bloghome/2018/6/27/kodak-gold-200-the-latitude-of-consumer-colour-negative-film) informs the need to test exposure changes, without providing a scan-independent target.

Use the existing FilmLab v4 stock with scene analysis v2 in the native isolation tool. Existing Gold YAML and app behavior remain unchanged. No new color solver or profile inheritance was introduced. `gold_character_v1` reduces red/orange, yellow/green and cyan/blue compression, highlight desaturation and compression crosstalk, and adds cyan/blue gains. This is an authored test, not a claim of measured film parameters. `gold_character_v2` keeps those changes and reduces highlight crossover a/b from 0.22/0.30 to 0.08/0.12. All other settings are inherited from the current profile.

Every render uses film EV 0 unless noted, 1024-long-edge previews and grain, halation and bloom off. This isolates tone and color; it is not a final full-effects render. The image baseline is the tool's developed RAW, not a calibrated capture on film. Frames are not matched to Gold scans, so observations assess the proposed look rather than establish exact stock accuracy.

## Findings

On the coastal flower, the baseline sky is blue. It remains blue through the dumped material/compression stage but becomes beige after the color-grading stage in the first candidate. Reducing the profile's highlight crossover in the second candidate restores a blue sky while retaining warm flower colors. This stage comparison identifies where the displayed change appears; it does not prove every component of the color-grade implementation or a physical film cause.

| Scene | Candidate review |
| --- | --- |
| Coastal flower / `9503186366.rw2` | Revised sky is muted blue, water remains deep blue, and the flower is a dense red-orange with yellow highlights. Green vegetation is warm and separated from the water. The sky is still less colorful than the supplied pool reference; that reference depicts a different scene and cannot determine a target RGB value. |
| Garden portrait / `P1011077.RW2` | Copper hair and pink flowers remain distinct from green foliage. Yellow-greens are strong, and some foreground flowers are pale. Evaluate whether the warm foliage is stock character or excessive grading against more controlled examples. |
| Studio portrait / `0J5A9961.cr2` | Red-pink background and clothing remain vivid; skin becomes notably golden relative to the developed baseline. This is an ordinary hue response, not a semantic skin treatment. Inspect other complexions and lighting before accepting its strength. |
| Waterfront / `9344998941.rw2` | Blue sky and water retain substantial density; white building is bright and cool shadows remain distinct. The upper building's highlight separation is limited, requiring exposure and source-clipping analysis. |
| Night lamp / `4592278954.raf` | Blue sky remains saturated; red and amber signals separate against deep shadows. This scene lacks the mixed green/amber lighting in the reference, and a stronger mixed-light test remains necessary. |
| Flower at +1 film EV | Sky and foreground become visibly paler and brightest regions lose separation; the flower retains red-orange. This requires a dedicated highlight/EV investigation, not an assertion that +1 should reproduce an unmatched lab scan. |

Grain, realistic highlight rollover across a broader bracket, additional portraits, a mixed-light night, and preview/export consistency remain unverified. Tone curve parameters were not reauthored. Consequently this is a useful starting candidate, not a complete or calibrated Gold V2 stock.

## Reproduction

The active build target is `dfee_grain_structure_assay`. Each output directory must be new. Example:

```powershell
python tools/research_storage.py run --output test-outputs/gold-review-new --limit-mib 24 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . E:/new_raws/9503186366.rw2 test-outputs/gold-review-new gold_200 gold_character_v2
```

Append `1` for +1 film EV. The `control` variant uses the current Gold profile with the same isolation settings. Existing outputs are `test-outputs/gold-v2-{trial,revised}-{flower,garden,waterfront,night,portrait}-20261203`; control comparisons exist for flower and portrait. Review `stages/v2/40_final.jpg` and earlier named stages. These are regenerable research outputs and their retention is subject to the workspace storage budget.

## Next gate

Trace the +1 highlight response using neutral/colored ramps and more scenes; compare grain-on previews and export at matched scale; review a mixed-light night and additional portraits. Run stock and preview/export regressions before any app promotion. Keep the earlier CineStill exposure-test failure separate from this Gold investigation.

## +1 EV Investigation

Three cases were rendered with the same candidate, placement and controls: flower, garden and waterfront. Each was reviewed at film/output EV 0/0, +1/0, +1/-1 and +1/-0.4. The output adjustment uses the actual post-film Exposure control; the film control acts before the stock response. Grain and light effects remain off. The -0.4 EV output is a common visual comparison, not a measured brightness match; -1 EV is visibly too dark in all three. The comparisons are not equivalent to a physically matched film bracket or a lab's per-negative scan balancing.

- Flower: +1/0 yields a pale cyan sky and lighter, less differentiated yellow and sand, while the red flower remains present. +1/-0.4 restores some visual depth, though sky and bright foreground remain paler than 0/0. In the +1 stage previews the sky is already light at the tone stage and grows less blue in the color-response stage, before final color grading. Stage JPEGs are clipped display previews; they cannot determine whether underlying linear data are clipped or measure a stage's exact contribution.
- Garden: +1/0 lightens the foliage and warm hair, and bright flowers become paler while pink/magenta flower families remain distinguishable. +1/-0.4 restores some body, but neither rendering establishes which amount of highlight compression is correct for a real scan.
- Waterfront: +1/0 opens the lower walkway and lightens blue water and sky; the white building retains some window patterns, while its brightest face has limited separation. The +1/-0.4 result restores darker blues and a warmer pale sky. Source clipping and possible pre-existing highlight loss have not been measured.

The evidence supports a **combined tone/color/readout investigation**, rather than identifying a single defective stage. The previously stated concern that +1 is intrinsically wrong for Gold remains a hypothesis: output brightness changes explain part of the appearance, and fixed-output film exposure cannot be equated directly to an independently balanced negative scan. Test linear intermediate values and controlled neutral/colored ramps next, including source clipping, before changing the shoulder or highlight chroma controls. Preserve 0 EV appearance while comparing candidates; do not compensate by silently changing scene exposure.

Evidence: `test-outputs/gold-v2-revised-{flower,garden,waterfront}-20261203`, `gold-v2-revised-flower-plus1-20261203`, and `test-outputs/gold-ev1-{garden,waterfront}-20261203`; output-adjusted sets are `test-outputs/gold-ev1-outminus1-{flower,garden,waterfront}-20261203` and `gold-ev1-outminus04-{flower,garden,waterfront}-20261203`. Set `DFEE_RESEARCH_OUTPUT_EV` to `-1` or `-0.4` for the documented `--profile-isolate` command and append film EV `1`.

## Color And Exposure Isolation

Two research variants use the same candidate: `gold_v2_no_highlight_desaturation` sets the hue-saturation highlight desaturation value to zero; `gold_v2_no_crossover` zeroes the stock shadow/highlight crossover values. These are isolation experiments, not proposed defaults. At +1 film EV on the flower, removing highlight desaturation gives the yellow flower and foliage more vivid color; removing crossover chiefly reduces warm bias. Neither change alone establishes film fidelity. Results: `test-outputs/gold-ev1-{nohighlight,nocrossover}-flower-20261203`.

The existing stock-character patch probe was extended with `--profile-root` so it can read the isolated candidate without altering application profiles. It measures 8-bit JPEG output from a 16-bit encoded-sRGB TIFF through the developed-input path. The EV values below scale the input chart, **not the RAW film-exposure control**. These are engine observations, not Gold film measurements; the input gamut, shared view, quantization and other stages affect them. 170 of 185 patches were in range.

For input Oklab chroma 0.05, at chart EV 0 versus +1, input hue 240 degrees gives output chroma 0.047 versus 0.031; its output chroma relative to the same-exposure no-stock control changes from 0.98 to 0.50. Input hue 60 degrees gives output chroma 0.058 versus 0.082 and no-stock ratios 1.15 versus 1.30. The output hue 240 patch moves from 237.0 to 233.9 degrees; the 60 patch remains around 64 degrees. These sampled coordinates are not literal sky or flower measurements. They demonstrate a hue-dependent result in this particular developed-input probe, not a universal exposure law.

At chart EV +1, turning off highlight desaturation changes the hue-240 output chroma from 0.031 to 0.041, Oklab L from 0.683 to 0.679, and hue from 233.9 to 238.9 degrees. For hue 60, chroma changes from 0.082 to 0.093 and L from 0.685 to 0.681. The mechanism affects multiple color families and hue as well as chroma; globally disabling it would not be an isolated blue fix. Reported lightness is perceptual output lightness, not physical dye density.

Reproduce under the storage guard with `tools/stock_character_probe.py OUTPUT --stocks gold_200 --profile-root test-outputs/gold-v2-revised-flower-20261203/profile-root`; use the no-highlight experiment's `profile-root` for the comparison. Reports: `test-outputs/gold-v2-color-probe-20261203/report.json` and `gold-v2-nohighlight-probe-20261203/report.json`.

**Decision:** preserve the candidate while assessing whether its blue/cyan highlight loss is desirable against Gold references; test hue-selective controls and tone separately across RAW scenes and neutral/colored ramps before a stock adjustment. This probe does not resolve RAW clipping, actual film EV response, grain or preview/export parity.

## Blue/Cyan Highlight-Hold Trial

`gold_v2_blue_highlight_hold` isolates an existing profile setting: it sets `hue_saturation_response.cyan_blue_highlight_compression` from the candidate's 0.26 to 0.0. It retains the candidate's global highlight desaturation, tone, crossover and other settings. This is a maximum-range test of an existing hue-specific control, not evidence that zero is a calibrated Gold value.

At chart EV +1 and input chroma 0.05, the 240-degree patch changes output chroma from 0.0314 to 0.0385, Oklab L from 0.6833 to 0.6786 and output hue from 233.9 to 236.8 degrees. The 180-degree patch changes chroma 0.0523 to 0.0557. At the reported precision, the 0-, 60-, 120- and 300-degree patches are unchanged. These are developed-TIFF/8-bit JPEG probe observations and do not measure real-film response or a RAW film-EV sweep. The values demonstrate that color lightness and hue can shift alongside chroma.

At +1 film EV, the coastal-flower and waterfront sky/water become somewhat more cyan/blue; the visual difference is moderate and the bright areas remain pale. The garden portrait changes little overall: its warm hair, pinks and greens remain broadly similar. Mean absolute RGB code differences across the full 1024px JPEG are 1.706 flower, 2.213 waterfront and 0.126 garden; these are whole-frame differences, not perceptual fidelity scores. At film EV 0 the respective whole-frame differences for coastal flower and night traffic-light controls are 1.175 and 0.022. JPEG quantization affects these figures.

Results are in `test-outputs/gold-bluehold-{flower,waterfront,garden,flower0,night0}-20261203`, with the patch report in `test-outputs/gold-bluehold-probe-20261203/report.json`. The stock YAML and application defaults remain unchanged. Grain, light effects and export were not tested here.

**Decision:** the targeted existing control works and is a more selective experiment than disabling all highlight desaturation. Its reduction in pale blue is visually limited, and the test does not prove the resulting color matches Gold. Keep it provisional; evaluate at multiple exposure levels, against identified Gold photographs and additional hue/skin controls, then address the remaining tone/readout contribution separately. Do not combine the change with automatic exposure matching.

## Complete Look Trial

`gold_v2_complete_trial` combines the provisional color changes and blue/cyan highlight-hold experiment with correlated stock grain and restrained halation. The trial sets grain strength 0.22 and size 0.42, `grain.default_model=correlated`, and halation strength 0.06 in an isolated scratch profile. Bloom is explicitly 0; it remains a separate user-controlled effect. These are authored trial values, not measured Kodak material data. The active app profile remains unchanged.

An initial strength of 0.34 was visually too intrusive in the flower and waterfront skies at 1024px. The 0.22 trial is less intrusive in the flower sky, but the night traffic-light preview remains much smoother than daylight. This may involve tonal response, source luminance or preview sampling; the images do not isolate a root cause. Texture should be checked at matched native scale and in export before acceptance. Kodak describes fine grain and high sharpness in [E-7022](https://business.kodakmoments.com/sites/default/files/files/products/E7022.pdf), while [The Darkroom](https://thedarkroom.com/film/gold-200/) notes that 35mm grain can be noticeable; neither source establishes a screen-resolution-specific strength.

The flower's red-orange remains vivid against blue water and warm greens; the portrait retains warm color with saturated pink fabric. The waterfront has deep blue water and a bright building. In the night scene the blue sky and amber lights remain distinct, but the lamp's glow cannot establish Gold-specific halation behavior without a controlled comparison. No separate bloom-on evaluation has been completed. The combination should not yet be described as a finished or validated Gold V2 stock.

Rendered previews: `test-outputs/gold-full-soft-{flower,portrait,waterfront,night}-20261203/stages/v2/40_final.jpg`; earlier 0.34 previews: `test-outputs/gold-full-{flower,garden,waterfront,night}-20261203`. Reproduce using the prior `--profile-isolate` command with variant `gold_v2_complete_trial`. Its scratch profile is the authoritative authored candidate; no app integration or stock-tag change is implied. Open tasks: same-strength native-scale/export grain review, night tonal distribution, halation-off/on and bloom-off/on comparisons, and preview/export and saved-edit regression checks.

## Development App Integration

The candidate's settings were copied to `profiles/stocks/gold_200.yaml` and the desktop catalog now marks Gold as V2. This affects the stock's existing profile, so existing saved edits using Gold may render differently; explicit user controls continue to apply. Stock grain now selects correlated by default. Bloom remains a separate user control and its normal default is unchanged. This is a development build integration, not a claim of stock calibration or an installer release.

At 1024px, night light-off, stock-halation and bloom-15 comparisons are in `test-outputs/gold-light-none-night-20261203`, `gold-full-soft-night-20261203`, and `gold-light-bloom-night-20261203`. Mean absolute JPEG RGB code differences relative to light-off were 0.149 for halation and 0.492 for bloom; the different operations are visible in the output, although this does not establish physical accuracy. Halation remained restrained and bloom is not baked into the stock.

Grain-on preview vs area-reduced full-resolution JPEG export produced mean absolute RGB differences of 1.26/255 for flower and 3.87/255 for night; night p95 was 10 codes. Night grain-off gave 3.87/255 and p95 10, indicating the mismatch is not primarily caused by grain. These whole-image metrics include JPEG compression, preview/export sampling and tone differences; they are not a grain-scale parity certification. Evidence: `test-outputs/gold-export-{flower,night,night-nograin}-20261203`. Full-resolution grain crop inspection, origin of night preview/export mismatch, Gold's tonal grain distribution and mixed-light visual review remain open. Do not state preview/export parity or Gold calibration is complete.
