# Research RAW Context V1

COL-01B B1, 2026-11-19. Native technical RAW research path only.
No tone, film curve, working RGB arithmetic or shipping default is changed.

## API And Provenance

`dcp::SceneLinearRaw::context_json` contains `schema_version=1`,
`kind=research_raw_context_v1`. Both `dfee_scene_linear` and
`dfee_density_preview` embed this object under `raw_context` in their existing
JSON reports. Outer report schemas/commands remain unchanged; the nested object
has its own version. No endpoint or service is added.

Fields include selected camera neutral and camera identifiers, inferred white xy,
calibration interpolation weight, applied/clamped camera white, forward-matrix
selection, original numeric profile matrices/flags/illuminants, exact applied
camera-to-working matrix (INCLUDING explicit EV gain), and explicit gain/EV.
Profile selection label is added by the file wrapper. In-memory callers have
their supplied numeric profile but no invented source-file attribution.

`RawInput::decode_context_json` records the actual decoder version, requested
settings, integer output precision/scale, postprocess maximum/black/multipliers,
warnings, source-WB-already-applied flag and per-channel zero/maximum output-code
counts. An empty object means unknown/in-memory decode context. Malformed JSON,
non-object context or unsupported nested schema fails technical development.
Selected WB is not a measured SPD; inferred xy is not an illuminant identity.
Sensor headroom remains explicitly unknown. No temperature is silently converted
to a unique daylight/tungsten spectrum.

The profile loader fingerprints the EXACT parsed bytes (FNV-1a64, hex, plus size
and absolute file path), not a second read after parsing. FNV is a reproducibility
fingerprint, NOT a cryptographic guarantee. The offline auditor checks that the
file still matches that fingerprint/size before attaching its SHA-256. Numeric
matrix/illuminant/flag provenance also gets a canonical JSON SHA-256, so matrix
changes cannot hide behind an unchanged profile label. There is no new native
crypto dependency. RAW-file SHA-256 is recorded at AUDIT time, explicitly not as a
native decode-time identity proof. Source files must remain unchanged between
decode and audit; do not treat these records as tamper-proof attestations.

OpenCV double-precision SVD measures the 2-norm condition number and inverse.
The existing technical postpass measures inverse recovery error against the
decoded camera samples before working-space transformation. Reports include:

- `matrix_condition_number_2`: applied matrix singular-value ratio.
- `inverse_matrix_residual_max`: max absolute element of `A*inverse(A)-I`.
- `decoded_camera_inverse_max_abs_error`: largest recovered-camera channel error
  after the working image has been rounded to float. This is NOT CFA/sensor or
  spectral recovery error, and the measurement does not restore lost pixels.

The offline auditor independently checks conditioning, inverse residual, numeric
profile shapes/finiteness and selected-neutral positivity. Its current acceptance
limits are 1e-10 matrix residual and 1e-5 decoded-camera absolute error, in decoded
relative units. Malformed inputs, changed/missing source profiles and invented
sensor/SPD certification fail with a logged error rather than a partial success.
Canonical numeric hashes exclude labels/paths; full input-report SHA also binds
the supplied report and other metadata. No additional image-sized storage is used.
Extra audit arithmetic is research overhead, not a production performance result.

## Decoder Audit

Installed decoder reports LibRaw `0.22.1-Release`. Reviewed upstream tag 0.22.1:

- [dcraw_process.cpp](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp)
  invokes maximum adjustment and scaling unless their separate controls disable
  them. Disabling auto brightness does NOT disable auto scaling/maximum adjustment.
- [scale_colors implementation](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_utils_dcrdefs.cpp)
  applies user multipliers, black/max normalization and scale factors. Special
  already-WB camera formats can alter the effective multipliers; requested unity
  WB alone does not establish untouched sensor coordinates.
- [mem_image.cpp](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/mem_image.cpp)
  writes processed integer data through its curve table. Our float conversion
  occurs AFTER that process. No inverse of the later camera matrix undoes it.

Both audited NEFs use requested `no_auto_bright=1`, `no_auto_scale=0`,
`adjust_maximum_thr=0.75`, unity user multipliers, linear requested gamma and
highlight mode 0. Maximum output codes were observed; they are not tagged as
sensor clipping because we have not matched them against original CFA samples
and per-channel sensor white levels. No decoder replacement, scaling-policy
change or highlight-reconstruction experiment is part of B1. Upstream tag review
is not an independent source/build attestation of the installed DLL.

## Run And Test

Use the existing configured MSVC/vcpkg build. Research Python dependencies are in
`cpp_engine/experiments/requirements-film-record-benchmark.txt`; no new app or
server dependencies. All output names below must be unused.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_linear dfee_density_preview dfee_scene_linear_tests -- /m:1
$env:PATH="$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
& cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_scene_linear.exe E:/new_raws/0905196799.nef cpp_engine/out/build/context-new.pfm 0 --half
python cpp_engine/experiments/raw_context_audit.py cpp_engine/out/build/context-new.pfm.json --output cpp_engine/out/build/context-audit-new.json
python -m pytest cpp_engine/tests/test_raw_context_audit.py -q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R dfee_scene_linear_tests --output-on-failure
```

The auditor accepts multiple input reports before `--output`; it never decodes,
changes or writes a source image/profile. JSON logs go to stderr with start,
per-report verification, complete/error events. Exit 0 means all inputs verified;
1 means failure. Reports use exclusive creation and remove their own partial
output on write/close failure, via the existing benchmark helper. Existing outputs
are never replaced. No server startup is needed.

Native tests include zero/positive/signed coordinates, explicit EV -16/0/+16,
inverse and metadata consistency, matrix changes behind an unchanged label,
forward/color-matrix paths, missing WB, singular/nonfinite profiles/pixels,
invalid context and exact-byte source fingerprinting. The separate RAW test
command accepts `--raw path.nef` to verify a real decoded-camera inverse and +1 EV
equivalence. Existing legacy Debug TEST-01 is not waived by these scoped checks.
