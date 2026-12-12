# Velvia 100 Profile: Data, References and Colour Fit

Date: 2026-12-13. Status: draft for approval.

## Intent

Fujifilm Velvia 100 (RVP100) should read as Velvia 100: a dense, steep, very saturated slide. Today
it is an authored v4-era profile with no colour character, and it renders through the
negative-stage path. This project moves it onto the reversal stage, built in
`feat/reversal-pipeline`, using Fuji's own published data. It then studies real Velvia 100
photographs and fits the colour character to them. The process repeats the Kodachrome 64 work.

The film is reproduced faithfully, faults included. Velvia 100's faults are milder than Velvia 50's:
- skin pushes red-orange;
- open shade drifts magenta or purple;
- bright skies can block to dense blue.

The user chose faithful reversal behaviour for Kodachrome and kept it here by default.

## Goals

1. **Density data.** Add a `reversal_density` block to `profiles/stocks/velvia_100.yaml`, digitised
   from the vector curves in Fujifilm's *FUJICHROME Velvia 100 Professional [RVP100] Product
   Information Bulletin*, Ref. AF3-202E (2005), page 8:
   - characteristic curves: Daylight, E-6/CR-56, Status A;
   - spectral dye density, used for crosstalk.
   With this block present, Velvia 100 takes the reversal stage on filmic_v5 without engine changes.
2. **Colour guide.** Write `docs/scene-to-film/velvia100-color-character-guide.md` in the shape of
   the K64 guide. It sets out per-family appearance goals, failure criteria and evidence limits,
   drawn from the bulletin (its "Technologies" section claims extended colour for sunsets, sunrises
   and greenery, and less muddiness) and from published reviews and comparisons.
3. **Reference corpus.** Build a register and metrics of Velvia 100 photographs from Wikimedia
   Commons (~45 files) and from Openverse's Creative Commons Flickr index (several hundred).
   - Record licence, creator and source for every file.
   - Keep the two sources separate in the metrics so they can be compared.
4. **Colour fit.** Run at most 4 authored rounds on the 19-photo review set. Measure each round
   against the corpus and judge it against the guide's failure criteria. Then write the review
   record `docs/film-look-development/velvia100-reversal-review-01.md`.

## Non-goals

- Velvia 50, Provia, Astia, and Velvia 100F, which is a different film.
- Reciprocity and long-exposure colour shifts. The bulletin has the data, but the engine has no
  exposure-time input.
- Engine changes. If the reversal stage cannot express Velvia 100, stop and report; do not extend
  it inside this project.
- Fuji camera "Velvia" film simulations as a reference. They are a digital interpretation, not
  the film.

## Anti-goals

These would make the work a failure even if every test passes:
- milky or lifted shadows, including a fog added to match flared scans;
- clear film rendering tinted rather than white;
- a profile that is just "more saturation", with the same hue shifts as Provia scaled up;
- any claim of accuracy or parity. The corpus is web scans; its deltas are directions.

## Constraints

- `test_core` requires Velvia 50 and Velvia 100 to share `hue_saturation_response.saturation_boost`
  (within 0.01). Fit through Velvia 100's own palette (`authored_character`), `color_response`,
  `hue_chroma_gain`, density and compression. Do not change the shared boost, and do not edit that
  test.
- The `test_core` ordering assertions must keep holding:
  - Velvia 50's gamma and grain are above Velvia 100's;
  - Velvia 50's latitude is below Velvia 100's;
  - Kodachrome's gamma is below Velvia 100's.
  If the reversal block makes one meaningless, rule on it in the ledger rather than editing it
  silently.
- The preview goldens use Velvia 50, not Velvia 100. Never rebaseline goldens.
- Corpus tooling uses only public APIs that need no key and no bot-check bypass:
  - Commons: MediaWiki API;
  - Openverse: `api.openverse.org/v1/images`, anonymous, at most 240 results per query.
  - Lomography is excluded: it sits behind a Cloudflare challenge and is heavy on cross-processing.
  - Flickr's own API is excluded: no key is available.
- Corpus filtering. Drop files whose title, description or tags indicate any of:
  - cross-processing (`xpro`, `cross`, `c41`, `crossprocessed`);
  - Velvia 100F (`100f`, `rvp100f`) or Velvia 50 (`velvia50`, `rvp50`);
  - heavy editing.
  Thumbnails are measured and then discarded. The committed register holds metadata only.
- Research outputs go under `test-outputs/velvia100-research/` within the 1 GiB research budget.
  Review renders are ~1024 px preview JPEGs named `velvia_100_<subject>.jpg`.
- Never add Co-Authored-By lines; stage only our own files; never merge without asking.
- Rebuild Release after any desktop change, though none is expected.

## Approaches Considered

| Topic | Options considered | Decision |
| --- | --- | --- |
| Density data | A raster tracer, or the vector sheet | The 2005 bulletin's curves are vector paths, so `tools/reversal_datasheet_data.py` reads them directly. No tracer is needed. |
| Reference corpus | Commons only (~45, too thin); Flickr API (no key); Lomography (bot-blocked, cross-processed, all rights reserved); a hand-picked folder (declined) | **Commons + Openverse (CC Flickr)**, which has provenance and volume and needs no key. |

## Decided

- Faithful reproduction, including faults.
- Velvia 100 first, on its own; Velvia 50 comes later.
- The corpus sources above.
- The K64 process: data, then guide, then corpus, then fit.

## Left to the Builder

- Calibrating the AF3-202E frame and axes:
  - The characteristic curves run log H −3.5..1.0 and D 0..4.0.
  - Line styles: R solid, G dash-dot, B dashed.
  - The dense-end order is G > B > R.
  - Dashed paths may arrive as many short segments; join them by x before sampling.
  - The overlay PNG must show the samples landing on the printed curves.
- The aim convention is the same as K64: grey sits where green is clear film + 1.0, per layer.
- Generalising `tools/reversal_reference_metrics.py` from Kodachrome to a `--stock` / query
  configuration, and adding an Openverse source with polite pacing and backoff.
  - Keep its `--self-test`.
  - Use subject balancing suited to Velvia's landscape-heavy corpus: cap landscapes so flowers,
    people and city frames still count.
- Which authored fields move in each round, within the constraints above.
