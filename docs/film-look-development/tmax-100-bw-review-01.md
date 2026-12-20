# T-Max 100 black-and-white review 01 (2026-12-20)

Tone fit of `profiles/stocks/tmax_100.yaml` on the black-and-white negative stage. The
profile uses the `bw_negative_density` block from Kodak F-4016 (`tmax-100-bw-negative-data.md`)
and the derived grey weights. The target is
`docs/scene-to-film/tmax-100-tone-character-guide.md`. Method as in
`tri-x-400-bw-review-01.md`.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh tmax_100` (filmic_v5, analysis v2, Auto scan,
  Rendered Input 100, so the stage runs at strength 0.55) on the 19 review RAWs.
  - r0 is the old profile from `011f18d7`, restored temporarily for its render only.
  - r1 is the new profile.
- **Sweep.** `dfee_bespoke_portra800.exe` on portrait_window (`1100570.RW2`) and skyline_a
  (`3176300982.cr3`):
  - Film exposure −2..+2 at Push 0;
  - Push −2..+2 at exposure 0;
  - EI 400 as shot (exposure −2, Push +2).
- **Metrics.** `measure_mono` from `tools/reversal_reference_metrics.py`, on OKLab L, plus the
  Tri-X review's three scratch separations on a 128 px box-downsampled L:
  - `sh_sep` = p25 − p2;
  - `mid_sep` = p75 − p25;
  - `hi_sep` = p99 − p75.
- **Corpus.** `tmax_100-reference-metrics.json`: 13 Commons files measured, all main, none
  pushed. Eleven are one photographer's scans; two (`Tmax100 Grain.png`,
  `Tmax100 GrainNoProfile.png`) are grain test frames with no tone range. The corpus column
  below is the 11 photographs. It is not a usable target (see Accepted deviations), so the
  Tri-X corpus (107 main scans) is shown for scale.
- **Limits.**
  - The review RAWs are digital captures developed through the film model.
  - The corpora are web scans, usually levelled.
  - The numbers show directions, not accuracy. No parity claim is made.

Contact sheets (r0 left, r1 right) are in [`bw-review/`](bw-review/):
- `tmax_100_portrait_window.jpg`, `tmax_100_portrait_indoor.jpg`, `tmax_100_skyline_a.jpg`;
- `tmax_100_red_food_board.jpg`, `tmax_100_flowers_a.jpg`, `tmax_100_car_e.jpg`;
- `tmax_100_sweep.jpg`. Its rows are exposure −2..+2, then push −2..+2, for each photo.

## Rounds (median over the 19 renders; corpus median with IQR)

| Metric | T-Max corpus (11) | Tri-X corpus (107) | r0 (old) | r1 (kept) |
|---|---|---|---|---|
| black_p1 | 0.168 (0.134–0.173) | 0.085 | 0.000 | 0.000 |
| black_p5 | 0.222 (0.187–0.267) | 0.150 | 0.000 | 0.000 |
| hi_p95 | 0.910 (0.878–0.970) | 0.949 | 0.792 | 0.805 |
| hi_p99 | 0.979 (0.973–0.990) | 0.991 | 0.864 | 0.891 |
| top_decile_sep | 0.122 (0.056–0.202) | 0.093 | 0.103 | 0.145 |
| mid_slope_25_75 | 0.658 (0.541–0.745) | 0.795 | 0.883 | 0.708 |
| local_gradient | 0.033 (0.020–0.045) | 0.043 | 0.038 | 0.034 |
| shadow_gradient_energy | 0.027 (0.018–0.036) | 0.039 | 0.023 | 0.030 |
| sh_sep / mid_sep / hi_sep | (not measured) | (not measured) | 0.159 / 0.400 / 0.206 | 0.199 / 0.346 / 0.228 |
| bands L 0–.2 / .2–.4 / .4–.6 / .6–.8 / .8–1 | .034 / .243 / .245 / .218 / .137 | .111 / .215 / .182 / .179 / .194 | .310 / .165 / .218 / .186 / .041 | .202 / .262 / .242 / .137 / .053 |

- **r0** (hand-authored curve, gamma 1.22, old weights 0.30/0.54/0.16) is punchy and blocks up
  the shadows: 31% of pixels fall in the lowest band.
- **r1** opens the shadows: the lowest band drops from 0.310 to 0.202, shadow separation rises
  from 0.159 to 0.199, and shadow gradient energy from 0.023 to 0.030. Mid slope falls to
  0.708; the top end separates more (top_decile_sep 0.103 → 0.145, hi_sep 0.206 → 0.228).
  - Per frame, mid slope falls on 17 of 19. It rises on portrait_street (0.290 to 0.409) and
    skyline_b (0.448 to 0.521), the same two frames as for Tri-X.
  - Skin and foliage print darker, and skies lighter, as the blue-heavy weights predict
    (guide table).
- **Kept: r1. No fit rounds r2–r4 were run.**
  - Grain is the only free parameter in scope. The flat-area grain probe (high-pass std of
    8-bit L, mid-tone flat regions) shows r0 and r1 at the same level: skyline_a 4.9 and 5.1,
    skyline_b 6.7 and 7.4, car_a 11.3 and 10.4, portrait_window 2.1 and 2.0. That is below
    Tri-X's r1 (7.7, 9.7, 11.4, 4.6), as the films' granularity (8 against 17) predicts.
  - The corpus gives no grain or tone target.
  - No weight adjustment is supported by data.

## Sweep (r1, Auto scan on, strength 0.55)

| Setting | portrait_window sh / mid / hi sep | top_decile_sep | skyline_a sh / mid / hi sep | top_decile_sep |
|---|---|---|---|---|
| exp −2 | 0.000 / 0.549 / 0.256 | 0.121 | 0.115 / 0.435 / 0.137 | 0.150 |
| exp −1 | 0.115 / 0.465 / 0.266 | 0.126 | 0.150 / 0.423 / 0.140 | 0.158 |
| exp 0 | 0.150 / 0.457 / 0.288 | 0.140 | 0.173 / 0.423 / 0.149 | 0.172 |
| exp +1 | 0.178 / 0.479 / 0.274 | 0.114 | 0.196 / 0.458 / 0.145 | 0.147 |
| exp +2 | 0.191 / 0.479 / 0.279 | 0.119 | 0.124 / 0.451 / 0.148 | 0.197 |
| push −2 | 0.218 / 0.392 / 0.248 | 0.126 | 0.168 / 0.365 / 0.129 | 0.148 |
| push −1 | 0.173 / 0.437 / 0.257 | 0.128 | 0.200 / 0.400 / 0.132 | 0.154 |
| push +1 | as push 0 | 0.140 | as push 0 (hi 0.148) | 0.172 |
| push +2 | 0.122 / 0.485 / 0.315 | 0.133 | 0.145 / 0.455 / 0.167 | 0.186 |
| exp −2, push +2 (EI 400) | 0.000 / 0.562 / 0.301 | 0.106 | 0.107 / 0.456 / 0.166 | 0.166 |

**Directions.**
1. **Underexposure loses shadow separation: holds.**
   - sh_sep goes 0.150 → 0.115 → 0.000 (portrait) and 0.173 → 0.150 → 0.115 (skyline) at −1
     and −2. Shadow gradient energy goes 0.013 → 0.004 and 0.022 → 0.015.
   - Blacks stay black (black_p1 0.000), so nothing goes milky.
2. **Highlights hold at +2, with no shoulder compression: holds. This is the expected
   difference from Tri-X.**
   - hi_sep at exposure 0 / +1 / +2: portrait 0.288 / 0.274 / 0.279, skyline 0.149 / 0.145 /
     0.148. That is a change of −3% and −1% at +2.
   - Tri-X r1 at the same steps: portrait 0.288 / 0.240 / 0.231 and skyline 0.154 / 0.130 /
     0.119, a change of −20% and −23% (`tri-x-400-bw-review-01.md`).
   - skyline_a's top_decile_sep rises at +2 (0.172 → 0.197), where Tri-X's falls (0.172 →
     0.168).
   - skyline_a's sh_sep drops at +2 (0.196 at +1 → 0.124; 0.173 at exposure 0), while
     portrait_window's keeps rising (0.191).
3. **Push raises mid/upper contrast more than shadows: holds, and more visibly than Tri-X.**
   - From Push 0 to +2: mid_sep +0.028 / +0.032, hi_sep +0.027 / +0.018, sh_sep −0.028 /
     −0.028. That is about a 6–8% rise in mid separation (Tri-X: 3%), because T-Max's +2 time
     (12.25 against 7.5 min) moves further along a steeper family.
   - Auto scan keeps it.
   - Push +1 develops exactly as normal by Kodak's printed table (EI 200 at 7 1/2 min), so it
     renders identically to 0. Not "fixed".
4. **Pull flattens: holds.** mid_sep goes 0.457 → 0.437 → 0.392 and 0.423 → 0.400 → 0.365;
   hi_sep falls too. Pull −2 is larger than Tri-X's because the engine clamped it at its 0.75
   contrast floor (data note, Push table).
   - The pull contrast was corrected after these renders (final-review fix: all-row CI trend,
     cap against the normal CI instead of the 6-min row); realised CI against normal went
     0.773 → 0.795 at −1, 0.650 → 0.750 at −2, and 1.320 → 1.304 at +2. The sheets and this
     table were not re-rendered, so the −2 row above is flatter than the current engine.

## Separation from Tri-X (r1 against Tri-X r1, same 19 RAWs)

What the curves predict, from each normal curve's gradient about the engine's grey (log H of
0.8/S + 1.0):

| Range about grey | T-Max 100 (7.5 min) | Tri-X 400 (6 min) |
|---|---|---|
| −4 to −2 stops | 0.527 | 0.385 |
| −1 to +1 stops (mid) | 0.589 | 0.575 |
| 0 to +2 stops | 0.642 | 0.608 |
| +2 to +4 stops (highlight end) | 0.823 | 0.608 |

Paired per-frame result (T-Max minus Tri-X; frames where T-Max is higher):

| Metric | Median difference | T-Max higher |
|---|---|---|
| mid_slope_25_75 | +0.009 | 11/19 |
| mid_sep | +0.004 | 13/19 |
| hi_sep | +0.003 | 16/19 |
| top_decile_sep | +0.003 | 15/19 |
| sh_sep | −0.004 | 6/19 |
| shadow_gradient_energy | −0.002 | 5/19 |

- **Mid slope: the direction the curves predict (a little higher), at about the predicted
  size.** The curves differ by 2% here; the renders by about 1%. Set medians: 0.708 against
  0.733, because the per-frame spread differs.
- **Highlight end: the predicted direction, but much smaller.** The curves are 35% steeper
  from two to four stops over; at exposure 0 the renders' top-end separation is higher on
  16/19 frames by only 1–2%. The difference shows clearly only in the +2 sweep (direction 2).
  The shared paper highlight toe, Auto scan and strength 0.55 all compress the top end.
- **Shadows: against the curves.** The T-Max curve is steeper from four to two stops under,
  but its renders separate shadows a little less (6/19 frames higher). Not investigated
  further; raised as an open point.

## Grade sanity check (shared scan grade 1.60)

- Tri-X: r1 median mid slope 0.733 against its corpus 0.795 (IQR 0.642–0.964).
- T-Max: r1 0.708 against its 11-scan corpus 0.658 (0.541–0.745). That corpus is one author.
- **Pooled:** the 38 renders give 0.725 (IQR 0.524–0.863); the 118 corpus photographs give
  0.756 (IQR 0.584–0.921). The renders sit inside the IQR, about 4% under the median.
- This does not show the grade is off: scans are often contrast-edited, and the pooled corpus
  is almost all Tri-X. HP5 (Task 8) completes the three-stock check. The grade was not changed.

## Accepted deviations and open points

- **Corpus shortfall.**
  - 11 usable photographs, one author, and no pushed scans, against an aim of 60 main and 10
    pushed. The corpus is not used as a target.
  - Openverse answered HTTP 429 to every query: its anonymous search limit (10 a day) had been
    spent, with Retry-After about 23 hours. Lomography (`871912688-kodak-t-max-100`) answered
    a Cloudflare 403 to a single check; it was not bypassed. A second, Commons-only run on the
    category "Photographs taken on Kodak T-MAX 100 films" found the same 11 frames.
- **Darker, lower-key than the scans,** as for Tri-X: band .8–1 is 0.053 and hi_p99 0.891.
  The shared paper toe is out of scope for a profile fit.
- **Hard blacks.** black_p1 and black_p5 are 0.000 in r0 and r1, as for Tri-X (mostly the
  developed-RAW path). Not lifted, by rule.
- **Highlight-end separation is weak at exposure 0** (see Separation from Tri-X). Reported to
  the user. Attenuation, curves and the shared grade are unchanged.
- **Shadow separation runs against the curves** relative to Tri-X. Open point.
- **Pull times are derived and extended** below Kodak's printed contrast-index range, and the
  engine renders −1 flatter than the chart target (0.795 against 0.857 of normal, because the
  traced 6-min curve is already 0.837); −2 sits at the 0.75 × normal cap (data note, Push table).
- **The table ends 4.6 stops above grey** (data note). Above that, density is held flat.

## Run record

- **Register (Openverse + Commons): 267 s**, 13 items (Commons answered
  `cirrussearch-too-busy` on one page; Openverse 429 on all five queries).
- **Register 2 (Commons category): 15 s**, 11 items, all already in run 1.
- **Corpus measurement:** 47 s, 13 items, 0 failed.
- **Renders:** r0 57 s; r1 60 s; sweep 67 s for 20 renders.


## Addendum: Lomography corpus (2026-12-20)

Measured here, after the review above. Lomography's film pages were read in a visible browser
session at the user's request (the site's Cloudflare check cleared on its own; nothing was
solved or worked around), sampled across the whole "Recent" listing as
`tools/lomography_reference_register.py` does, and parsed by that tool unchanged. Only links,
metadata and metrics are kept: `tmax_100-lomography-register.json`, `tmax_100-lomography-metrics.json`.

- Film page: `https://www.lomography.com/films/871912688-kodak-t-max-100/photos` (Film field "Kodak T-Max 100").
- Register: 122 photos from 57 photographers after the usual exclusions.
- Measured: 90 (83 main, 3 pushed, 4 filter-tagged,
  0 not monochrome); 9 downloads failed. Lomography's image server was
  intermittently returning 522 errors, so measurement stopped at the per-run time limit across
  3 runs rather than covering the whole register.

| Metric | Lomography median | Openverse/Commons median |
|---|---|---|
| black_p1 | 0.145 | 0.168 |
| black_p5 | 0.205 | 0.252 |
| hi_p95 | 0.946 | 0.937 |
| hi_p99 | 0.979 | 0.982 |
| mid_slope_25_75 | 0.642 | 0.564 |
| local_gradient | 0.026 | 0.026 |
| shadow_gradient_energy | 0.028 | 0.027 |

The r1 render median mid slope for this stock is 0.708 (from the review above, made
before the pull-extrapolation fix; normal development is unchanged by that fix). The two
corpora are different populations (scanners, labs, uploaders); neither is a target, and no
profile value was changed from them.
