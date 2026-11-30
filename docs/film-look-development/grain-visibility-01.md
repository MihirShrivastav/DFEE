# FilmLab Grain Visibility

Date: 2026-11-30. Status: initial candidate implemented for user review.

## What We Found

The older packaged app and the development app used the same Portra 800 stock
profile file. In a portrait Fit preview, the average grain-on versus grain-off
difference in the photo area was 1.10 for the older app and 0.39 for the current
app, on a 0-255 display scale. Their underlying rendering is not otherwise
identical, so this is a diagnostic, not a controlled measure of grain alone.
The 400% screenshots did not update reliably and cannot support a comparison.

Full-resolution portrait exports tell a different story: a 600-pixel skin crop
had grain-on/off average absolute differences of 2.28 in the older app and 2.36
in the current one. The older export was captured through the app; the current
export used the native assay. The scene rendering and seed may differ, so these
are approximate comparisons, not a matched texture measurement.

The current 2048-pixel detail preview measured 1.17 average difference across
the full image. Area-reducing the corresponding full exports measured 1.15.
Thus the fine grain is largely being averaged out as the image gets smaller,
rather than disappearing because the detail preview uses a different strength.
These are image-difference measurements, not measurements of real film grain.

## Change

The grain kernel now has a modest additional base scale. Grain amplitude is
unchanged; size remains monotonic, and the existing size and roughness controls
still act separately. At stock defaults, particles retain more visible structure
after reduction. This also changes manually set grain sizes, including existing
saved edits; no edit migration or stock-profile changes were made.

In the same portrait crop, the candidate grain-on/off difference is 2.35, while
the 2048-pixel detail difference rises to 1.70. The crop shows finer texture
without obvious broad clouds. On the outdoor red-car photo, the candidate's
paint crop differs from grain-off by 2.31 and the detail preview by 1.33. It
looks textured, although subjective review across more subjects remains open.
The candidate outdoor Fit comparison is 0.98 versus 1.47 for the old packaged
app; different rendering between builds limits that comparison.

The existing native spatial tests pass, including grain-off, determinism, cache
reuse, strength/roughness response and a new stock-to-manual-size monotonicity
check. Desktop Release builds. Existing UI control scripts complete on portrait
and outdoor RAWs, capturing individual strength, size and roughness settings.
Maximum manual size and strength can still look aggressive. This is an authored
appearance, not a calibrated physical grain measurement.

## Evidence And Limits

Retained selected crops: `test-outputs/grain-portrait-export-analysis-20261130`,
`grain-old-portrait-analysis-20261130`, `grain-portrait-candidate-review-20261130`
and `grain-outdoor-candidate-review-20261130`. Detail previews and UI captures
remain under their corresponding `grain-*` research folders. The first old-app
run failed because its packaged Qt folder lacks the offscreen plugin; a retry
using the installed matching Qt plugin succeeded. The first control sweep hit
its 96 MiB storage guard; its partial report is not a passing run.

Regenerable full-size TIFFs for the two photos were removed after crop review;
their reports and detail PNGs remain, so historical reports must not be read as
claiming the TIFFs are still present. No user photographs were removed. Current
research output is about 230 MiB, under the 1 GiB aggregate budget.

Next: user review of the development executable and selected crops. A true
native-resolution zoom preview remains separate work; the current detail preview
is capped at 2048 pixels. The installer and older packaged app were not rebuilt.
