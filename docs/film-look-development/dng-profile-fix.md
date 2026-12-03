# DNG Embedded Color Profile Fix

Date: 2026-12-03. The Sigma FP2 file `FP_00022.DNG` failed with `no colour profile for Sigma FP2`. The file contains DNG ColorMatrix1 and ColorMatrix2, illuminants 17 and 21, and an as-shot white balance. LibRaw 0.23.0-Snapshot202611 populated both matrices and illuminants but returned zero `parsedfields` flags. FilmLab previously required the color-matrix flag, discarded the matrices, found no camera fallback, and reported a missing profile.

The developer now accepts the embedded matrices based on finite, nonsingular values for a three-color DNG. It similarly validates optional second and forward matrices and falls back to a valid LibRaw camera matrix if the embedded primary is unusable. This avoids a camera-specific invented profile. LibRaw's [data structure documentation](https://www.libraw.org/docs/API-datastruct.html) describes these DNG color fields. This fix does not imply every DNG encoding, color layout, opcode or camera is supported.

The Sigma DNG was decoded at draft and full resolution, with a 6016 x 4012 full output, and its preview and JPEG export completed. `0481027099.dng` and `PXL_20260818_021544532.RAW_.dng` also decoded at draft and full size; the former worked before the fix as well. The Sigma preview was visually inspected; this does not establish calibrated color accuracy. Research reports and a selected preview are under `test-outputs/dng-audit-*` and `test-outputs/dng-fp-render-20261203`.

Remaining test gap: an authored, redistributable DNG regression fixture covering valid matrices with absent parsed flags and invalid/singular matrices has not been added. No user photos were modified.
