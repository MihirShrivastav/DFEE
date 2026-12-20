# HP5 Plus black-and-white review 01 (2026-12-20)

Tone fit of `profiles/stocks/hp5_plus.yaml` on the black-and-white negative stage. The profile
uses the `bw_negative_density` block from Ilford's HP5 Plus sheets: one traced curve, plus two
push rows **inferred** from Kodak's Tri-X data. Sources are in `hp5-plus-bw-negative-data.md`,
and the profile also carries the derived grey weights. The target is
`docs/scene-to-film/hp5-plus-tone-character-guide.md`. Method as in `tri-x-400-bw-review-01.md`.

**HP5's push is inferred, not data.** Push +1 and +2 use rows built by
`tools/bw_datasheet_data.py infer-push hp5_plus`. Pulls use the engine's extrapolation below
the normal row. The push sweep below therefore tests the inference, not Ilford's film.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh hp5_plus` (filmic_v5, analysis v2, Auto scan,
  Rendered Input 100, so the stage runs at strength 0.55) on the 19 review RAWs.
  - r0 is the old profile from `5c5e44c6`, restored temporarily for its render only.
  - r1 is the new profile.
- **Sweep.** `dfee_bespoke_portra800.exe` on portrait_window (`1100570.RW2`) and skyline_a
  (`3176300982.cr3`):
  - Film exposure −2..+2 at Push 0;
  - Push −2..+2 at exposure 0;
  - EI 1600 as shot (exposure −2, Push +2);
  - pull as used: EI 200 (exposure +1, Push −1) and EI 100 (exposure +2, Push −2).
- **Metrics.** `measure_mono` from `tools/reversal_reference_metrics.py`, on OKLab L, plus the
  Tri-X review's three scratch separations on a 128 px box-downsampled L:
  - `sh_sep` = p25 − p2;
  - `mid_sep` = p75 − p25;
  - `hi_sep` = p99 − p75.
- **Corpus.** `hp5_plus-reference-metrics.json`: 77 web scans measured (73 main, 3 pushed,
  1 filter-tagged, 0 failed). Register: `hp5_plus-reference-register.json` (153 items: 142
  Openverse, 11 Commons).
- **Limits.**
  - The review RAWs are digital captures developed through the film model.
  - The corpus is web scans, usually levelled.
  - The numbers show directions, not accuracy. No parity claim is made.

Contact sheets (r0 left, r1 right) are in [`bw-review/`](bw-review/):
- `hp5_plus_portrait_window.jpg`, `hp5_plus_portrait_indoor.jpg`, `hp5_plus_skyline_a.jpg`;
- `hp5_plus_red_food_board.jpg`, `hp5_plus_flowers_a.jpg`, `hp5_plus_car_e.jpg`;
- `hp5_plus_sweep.jpg`. Its rows are exposure −2..+2, then push −2..+2, for each photo.

## Rounds (median over the 19 renders; corpus median with IQR)

| Metric | HP5 corpus (73) | Tri-X corpus (107) | r0 (old) | r1 (kept) | Tri-X r1 | T-Max r1 |
|---|---|---|---|---|---|---|
| black_p1 | 0.143 (0.067–0.213) | 0.085 | 0.000 | 0.000 | 0.000 | 0.000 |
| black_p5 | 0.209 (0.140–0.301) | 0.150 | 0.085 | 0.000 | 0.000 | 0.000 |
| hi_p95 | 0.907 (0.876–0.952) | 0.949 | 0.779 | 0.808 | 0.808 | 0.805 |
| hi_p99 | 0.964 (0.943–0.980) | 0.991 | 0.842 | 0.904 | 0.898 | 0.891 |
| top_decile_sep | 0.088 (0.040–0.158) | 0.093 | 0.105 | 0.145 | 0.137 | 0.145 |
| mid_slope_25_75 | 0.597 (0.418–0.733) | 0.795 | 0.763 | 0.791 | 0.733 | 0.708 |
| local_gradient | 0.027 (0.022–0.035) | 0.043 | 0.035 | 0.036 | 0.036 | 0.034 |
| shadow_gradient_energy | 0.027 (0.019–0.044) | 0.039 | 0.024 | 0.030 | 0.031 | 0.030 |
| sh_sep / mid_sep / hi_sep | (not measured) | (not measured) | 0.164 / 0.354 / 0.184 | 0.209 / 0.363 / 0.239 | 0.226 / 0.348 / 0.219 | 0.199 / 0.346 / 0.228 |
| bands L 0–.2 / .2–.4 / .4–.6 / .6–.8 / .8–1 | .037 / .169 / .217 / .199 / .150 | .111 / .215 / .182 / .179 / .194 | .216 / .239 / .244 / .180 / .027 | .215 / .264 / .218 / .123 / .054 | .202 / .252 / .251 / .144 / .056 | .202 / .262 / .242 / .137 / .053 |

- **r0** (hand-authored curve, gamma 1.09, old weights 0.28/0.54/0.16) has a grey floor
  (black_p5 0.085) and a dim top end (hi_p99 0.842, band .8–1 0.027).
- **r1** has true blacks (black_p5 0.000), a brighter and better-separated top (hi_p99 0.904,
  top_decile_sep 0.105 → 0.145, hi_sep 0.184 → 0.239), and more shadow separation (sh_sep
  0.164 → 0.209, shadow energy 0.024 → 0.030).
  - Mid slope rises slightly (0.763 → 0.791). It rises on 13 of 19 frames and falls on six:
    car_e, flowers_b, flowers_c, portrait_indoor, portrait_market and portrait_street.
  - Skin, reds and foliage print darker, and skies lighter, as the blue-heavy weights predict
    (guide table).
- **Kept: r1. No fit rounds r2–r4 were run.**
  - Grain is the only free tone-adjacent parameter in scope. The flat-area grain probe
    (high-pass std of 8-bit L, mid-tone flat regions) gives these values:

    | Frame | r0 | r1 | Tri-X r1 |
    |---|---|---|---|
    | skyline_a | 6.0 | 7.9 | 7.7 |
    | portrait_window | 3.7 | 4.6 | 4.6 |
    | skyline_b | 7.5 | 9.9 | 9.7 |
    | car_a | 11.2 | 11.6 | 11.4 |

    So r1 is not below r0, and it sits level with Tri-X, as the near-equal print grain
    indexes (54 and 56) suggest. Ilford's sheets give no granularity figure, and the corpus
    gives no grain target.
  - No weight adjustment is supported by data.

## Sweep (r1, Auto scan on, strength 0.55)

| Setting | portrait_window sh / mid / hi sep | top_decile_sep | skyline_a sh / mid / hi sep | top_decile_sep |
|---|---|---|---|---|
| exp −2 | 0.000 / 0.545 / 0.281 | 0.143 | 0.067 / 0.485 / 0.141 | 0.159 |
| exp −1 | 0.000 / 0.576 / 0.285 | 0.138 | 0.115 / 0.465 / 0.137 | 0.154 |
| exp 0 | 0.097 / 0.506 / 0.291 | 0.137 | 0.154 / 0.452 / 0.138 | 0.159 |
| exp +1 | 0.154 / 0.502 / 0.250 | 0.105 | 0.187 / 0.473 / 0.119 | 0.116 |
| exp +2 | 0.191 / 0.479 / 0.234 | 0.133 | 0.142 / 0.451 / 0.107 | 0.161 |
| push −2 | 0.168 / 0.438 / 0.254 | 0.132 | 0.205 / 0.399 / 0.121 | 0.138 |
| push −1 | 0.145 / 0.462 / 0.266 | 0.134 | 0.187 / 0.417 / 0.124 | 0.144 |
| push +1 | 0.097 / 0.510 / 0.318 | 0.126 | 0.140 / 0.470 / 0.154 | 0.170 |
| push +2 | 0.085 / 0.529 / 0.330 | 0.107 | 0.122 / 0.498 / 0.169 | 0.165 |
| exp −2, push +2 (EI 1600) | 0.000 / 0.566 / 0.323 | 0.096 | 0.067 / 0.512 / 0.175 | 0.152 |
| exp +1, push −1 (EI 200) | 0.191 / 0.472 / 0.207 | — | 0.213 / 0.450 / 0.104 | — |
| exp +2, push −2 (EI 100) | 0.226 / 0.447 / 0.181 | — | 0.141 / 0.409 / 0.085 | — |

**Directions.**
1. **Underexposure loses shadow separation: holds.**
   - sh_sep goes 0.097 → 0.000 → 0.000 (portrait) and 0.154 → 0.115 → 0.067 (skyline) at −1
     and −2.
   - Blacks stay black (black_p5 0.000), so nothing goes milky.
2. **Overexposure compresses highlights: holds.**
   - hi_sep at exposure 0 / +1 / +2: portrait 0.291 / 0.250 / 0.234 and skyline 0.138 / 0.119
     / 0.107. That is −20% and −22% at +2, close to Tri-X's −20% and −23%. T-Max holds at −3%
     and −1%.
   - HP5's curve is a straight line to the end of the data (0.645 from 2 to 4 stops over), not
     a shoulder. The compression comes from the shared paper toe acting on a gradient close to
     Tri-X's (0.608), not from the HP5 data.
3. **Push raises mid/upper contrast more than shadows: holds, and push now visibly changes
   HP5 (inferred rows).**
   - From Push 0 to +2:
     - mid_sep +0.023 (portrait) and +0.046 (skyline), that is +5% and +10%;
     - hi_sep +0.039 and +0.031, that is +13% and +22%;
     - sh_sep −0.012 and −0.032.
   - For comparison, Tri-X gave about 3% in mid separation, and T-Max 6–8%.
   - Push +1 is not a no-op here: hi_sep +0.027 and +0.016, because Ilford gives EI 800 a
     longer time (9 1/2 min).
   - With one curve the engine could not push HP5 at all (Task 3), so this is the first
     visible HP5 push. Auto scan keeps it.
   - The difference is visible on `hp5_plus_sweep.jpg`: brighter, more separated upper tones
     at +2.
4. **Pull flattens: holds.**
   - At exposure 0: mid_sep 0.506 → 0.462 → 0.438 and 0.452 → 0.417 → 0.399; hi_sep falls
     too.
   - As used (overexposed and pulled, against the same exposure at Push 0): mid_sep falls at
     both EI 200 and EI 100 on both frames, from 0.502 to 0.472 and from 0.479 to 0.447
     (portrait).
   - A first build with inferred pull rows failed this check: Push −2 raised mid_sep to 0.543
     and 0.519, because the backward-run Tri-X shape stripped HP5's toe. Those rows were
     dropped (data note, Push table, step 6).
   - The pull contrast was corrected after these renders (final-review fix: all-row CI trend,
     cap against normal); realised CI against normal went 0.840 → 0.855 at −1 and
     0.767 → 0.750 at −2. The sheets and this table were not re-rendered.

## Separation from Tri-X (r1 against Tri-X r1, same 19 RAWs)

What the curves predict, from each normal curve's gradient about the engine's grey (log H of
0.8/S + 1.0):

| Range about grey | HP5 Plus (6.5 min, ILFOTEC HC) | Tri-X 400 (6 min, T-MAX dev.) |
|---|---|---|
| −4 to −2 stops | 0.377 | 0.385 |
| −2 to 0 stops | 0.661 | 0.543 |
| −1 to +1 stops (mid) | 0.672 | 0.575 |
| 0 to +2 stops | 0.653 | 0.608 |
| +2 to +4 stops (highlight end) | 0.645 | 0.608 |

Paired per-frame result (HP5 minus Tri-X; frames where HP5 is higher):

| Metric | Median difference | HP5 higher |
|---|---|---|
| mid_slope_25_75 | +0.056 | 17/19 |
| mid_sep | +0.016 | 15/19 |
| hi_sep | +0.007 | 14/19 |
| top_decile_sep | +0.003 | 11/19 |
| sh_sep | −0.018 | 3/19 |
| shadow_gradient_energy | −0.001 | 4/19 |

- **HP5's normal curve is not softer than Tri-X's in the data, and the renders follow the
  data.**
  - The brief expected a softer HP5. Ilford's 6 1/2-min ILFOTEC HC curve is 17% steeper than
    Tri-X's 6-min T-MAX developer curve over grey ±1 stop.
  - The HP5 renders are higher in mid slope on 17 of 19 frames. Shadows separate a little
    less, and the toe gradients are equal.
  - This compares two sheets in two developers. It does not compare two films.
- **The softer HP5 shows in the scans, not the sheet.** The HP5 corpus's mid slope is 0.597,
  against Tri-X's 0.795. The renders give the reverse ordering (see Accepted deviations).

## Grade sanity check (shared scan grade 1.60, three stocks)

- HP5: r1 median mid slope 0.791, against its corpus's 0.597 (IQR 0.418–0.733). That is above
  the corpus's upper quartile.
- Tri-X: r1 0.733 against its corpus's 0.795. T-Max: r1 0.708 against 0.658 (11 scans, one
  author).
- **Pooled (complete):** the 57 renders give 0.735 (IQR 0.535–0.881); the 191 corpus
  photographs give 0.712 (IQR 0.512–0.872). The renders sit inside the IQR, about 3% over the
  median.
- On the pooled check the shared grade is not off, and it was not changed. Per stock, the
  ordering is wrong: Tri-X renders are below their scans and HP5 renders well above theirs.
  The grade is shared, so this comes from the curves, not the grade.

## Accepted deviations and open points

- **HP5 renders are harder than HP5 scans** (mid slope 0.791 against 0.597).
  - This follows Ilford's curve (CI 0.61, above Kodak's Tri-X aim of 0.56). The scans may be
    softer because of developer choice, scanning, or Ilford's "practical" speed rating (2018
    p. 1).
  - Fit rounds may touch only grain and documented weights, so this is raised for the user.
    The curve, attenuation and grade are unchanged.
- **Push is inferred.** Rows for +1 and +2 come from Tri-X's T-MAX developer family. The +2
  row extrapolates that shape about 28% beyond the family's largest change. The same shape
  misses Tri-X's own D-76 rows by up to 0.14 density, so carrying it across developers is
  uncertain (data note).
- **The spec's "most in the upper straight line"** does not match the Tri-X data. Their slope
  change is largest 0.5–1.5 log H above the speed point, around grey. The inference follows
  the data.
- **Pulls use engine extrapolation,** with inferred (derived) times and the −2 at the 0.75 ×
  normal cap. Ilford
  prints no pull time for ILFOTEC HC.
- **Pushed corpus shortfall:** 3 scans (aim 10 or more). Openverse answered HTTP 429 after its
  first query, and Lomography (`871911956-ilford-hp5-plus-400`) a Cloudflare 403 to a single
  check. Neither was bypassed.
- **Darker, lower-key than the scans,** as for Tri-X and T-Max: band .8–1 is 0.054, against
  the scans' 0.150. Hard blacks (black_p1 0.000) are not lifted, by rule.

## Run record

- **Register (Openverse + Commons): 312 s**, 153 items, 802 excluded. Openverse gave 429 or a
  reset connection after its first query; Commons answered `cirrussearch-too-busy` twice.
- **Corpus measurement:** 333 s, stopped at the 330 s time budget. 77 measured, 0 failed.
- **Renders:**
  - r0 47 s and r1 51 s (19 each);
  - sweep 45 s (20 renders) with the first, five-row build, then 55 s for the sweep and the
    pull-as-used renders with the kept build.


## Addendum: Lomography corpus (2026-12-20)

Measured here, after the review above. Lomography's film pages were read in a visible browser
session at the user's request (the site's Cloudflare check cleared on its own; nothing was
solved or worked around), sampled across the whole "Recent" listing as
`tools/lomography_reference_register.py` does, and parsed by that tool unchanged. Only links,
metadata and metrics are kept: `hp5_plus-lomography-register.json`, `hp5_plus-lomography-metrics.json`.

- Film page: `https://www.lomography.com/films/871911956-ilford-hp5-plus-400/photos` (Film field "Ilford HP5 Plus 400").
- Register: 131 photos from 74 photographers after the usual exclusions.
- Measured: 64 (59 main, 4 pushed, 0 filter-tagged,
  1 not monochrome); 6 downloads failed. Lomography's image server was
  intermittently returning 522 errors, so measurement stopped at the per-run time limit across
  2 runs rather than covering the whole register.

| Metric | Lomography median | Openverse/Commons median |
|---|---|---|
| black_p1 | 0.134 | 0.143 |
| black_p5 | 0.178 | 0.209 |
| hi_p95 | 0.934 | 0.907 |
| hi_p99 | 0.966 | 0.964 |
| mid_slope_25_75 | 0.742 | 0.597 |
| local_gradient | 0.028 | 0.027 |
| shadow_gradient_energy | 0.026 | 0.027 |

The r1 render median mid slope for this stock is 0.791 (from the review above, made
before the pull-extrapolation fix; normal development is unchanged by that fix). The two
corpora are different populations (scanners, labs, uploaders); neither is a target, and no
profile value was changed from them.
