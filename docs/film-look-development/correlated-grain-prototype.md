# Correlated Grain Prototype

## Purpose And Status

This research-only FilmLab grain option explores visible, fine film-like
texture without the broad blotches seen in older high-size settings. It is an
authored approximation, not measured Superia grain, a film-chemistry simulation,
or a production-ready replacement. The shipping default is unchanged.

## How It Works

The existing grain pipeline generates seeded random fields at full-image
geometry. The prototype filters those fields with a small, positive kernel
combining fine and broader Gaussian shapes. This correlates neighboring samples
at two spatial scales. Kernel weights and scales are creative test parameters;
they are not measured particle sizes or a recovered stock profile.

The existing renderer then combines shared and less-correlated color layers,
applies its tone-dependent density response, and projects the field into the
preview. The same field approach is used for exports. The implementation reuses
bounded tiles and caches instead of storing a separate full-resolution grain
image per channel. Size changes correlation scale; strength controls amplitude;
roughness retains the existing distribution shaping. Neither changing size nor
strength guarantees natural grain. Projection and display resizing can affect
visibility, so evaluate both fit views and full-resolution output.

The research switch `DFEE_RESEARCH_CORRELATED_GRAIN=1` selects this kernel;
it is off by default. The field cache includes the kernel choice. The assay
sets the switch itself for its explicit correlated variants. Do not enable it
globally in the app as a way to ship the prototype.

The design draws on the general idea of spatially correlated, signal-dependent
grain in [AV1 film grain synthesis](https://github.com/AOMediaCodec/SVT-AV1/blob/main/Docs/Appendix-Film-Grain-Synthesis.md)
and [Newson et al.](https://edit.ipol.im/pub/art/2017/192/). It is not an AV1
decoder or an implementation of Newson's particle model; no GPL source was copied.

## Reproduction

Use the active Windows build from the workspace root. The research runner needs
an unused output directory; the RAW path below is the existing read-only fixture.
The first variant has grain strength 0.75; the softer variant has 0.50. Both
use size 0.85, the same scratch Superia color profile, and grain on.

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/grain-example-soft --limit-mib 20 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-isolate . E:/new_raws/9503186366.rw2 test-outputs/grain-example-soft superia_400 superia_grain_correlated_soft_v1
python tools/research_storage.py run --output test-outputs/grain-example-full --limit-mib 64 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --profile-export-check-correlated test-outputs/grain-example-soft/profile-root E:/new_raws/9503186366.rw2 test-outputs/grain-example-full superia_400
python tools/research_storage.py status
```

Use `superia_grain_correlated_v1` for the stronger comparison. The `40_final.jpg`
in `stages/v2` is a reduced preview, not a full-resolution export.

## Review And Open Work

The first prototype appeared more textured but too prominent in the sky at Fit.
The softer variant is intended for review, not an automatic approval. The
existing spatial tests pass with and without the research kernel; an initial
prototype failed the size-correlation test and was adjusted. We still need
visual review across smooth tones, skin, fine detail and shadows; native-scale
export and preview consistency at multiple sizes; deterministic and grain-off
checks for the final candidate; and a controlled runtime and memory comparison.
The user reference and online film scans are useful qualitative guides, not
matched calibration. Grain and Superia color-profile approval remain separate.
