# Neutral Density Reference Output V1

Status: opt-in native research output, not a measured scanner or calibrated stock.
Decision: [OUT-01A review](2026-11-18-negative-positive-output-review.md).
Current progress and issues: [worklog](film-rendering-worklog.md).

## Native Boundary

`film_density_output.hpp` defines `DensityReferenceOutput` and
`DensityReferenceOutputControls`. Construction copies an immutable material model;
it requires `AuthoredAsymptoticToeV1` and strictly invertible sampled record curves.
It does not change the stock, material curve, input matrix, coupling, Film Exposure,
technical RAW conversion or analysis. No desktop, HTTP endpoint or installer change.

The material API now exposes `image_density_at(record, log_h)` with the same
record/finite-exposure domain checks as `density_at`. It returns separate image
density, not rounded float total-minus-base in the authored low tail.

For an input material record excess E:

1. Invert that record's neutral image-density curve to equivalent log10 exposure x.
2. Evaluate `C(x)=(E_red(x)+E_green(x)+E_blue(x))/3`.
3. With `k=ln(10)*exponent`, compute the positive signal in log odds:
   `log(0.18/0.82)+log(expm1(k*C(x)))-log(expm1(k*C(reference)))`.
4. Add `(output_exposure_ev+balance_ev[record])*ln(2)` before the shared shoulder.
5. Apply a stable logistic to obtain an effective linear ProPhoto/D50 positive.

Zero E is zero output, independent of output EV/balance. Separate double image
density is consumed directly. Signed/nonpositive source records have already been
projected at the explicit material boundary. Positive sub-floor separation remains
unsupported, as documented for SH-01.

This neutralizes record-specific neutral tone-scale differences while retaining
the aggregate neutral density response. It does not simply return original scene
RGB, but with identity records/coupling off the color response becomes one shared
nonlinearity. Normalization can remove color behavior that another output aim
would retain. Never infer physical scanner or stock accuracy from neutral wedges.

### Inverse And Storage

Each source-knot interval is sampled into 256 subdivisions, retaining exact knot
endpoints. The per-record inverse uses lower-bound lookup and linear interpolation
in image density. Nonincreasing knots or a grid that ceases to be strictly
increasing at working precision are rejected, not silently repaired.

Below support, the inverse uses the authored exponential analytically. Above
support it uses the declared final-slope continuation analytically. Equivalent
exposure must be finite and within [-100,100] log10 units. These are extrapolated
model coordinates, not measured exposure or recovered sensor information.

`equivalent_log_h` is available for diagnostic round-trip tests; zero/negative
image density has no finite inverse and is rejected. `common_image_density`
evaluates C. `inverse_table_bytes` reports allocated table capacity, not total
process memory. The model/profile copy, vectors and runtime overhead are additional.

Material samples must belong to a compatible profile/model. Policy mismatch,
negative/nonfinite values, or image/total inconsistency are rejected. As in the
existing diagnostic view, the policy tag is not a cryptographic profile identity.
The output does not consume the sample's rounded transmittance to reconstruct
image density, preserving near-base differences that transmittance can lose.

## Controls And CLI

Defaults remain `diagnostic` output and `constant_low` tail. The new view requires
explicit opt-in of BOTH output and tail policies. No silent policy migration.

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_density_tests dfee_density_output_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug -R dfee_density --output-on-failure
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_density_preview dfee_density_output_tests -- /m:1
$env:PATH = "$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_density_preview.exe 'E:/new_raws/0905196799.nef' "$env:TEMP/neutral-density-reference.png" 0 0 --tail-policy authored_asymptotic_toe_v1 --output-view neutral_density_reference_v1
```

Output image and JSON paths must be new. Existing positional Film Exposure and
coupling remain unchanged. New named controls:

- `--output-view diagnostic|neutral_density_reference_v1`: explicit output policy.
- `--output-red-ev`, `--output-green-ev`, `--output-blue-ev`: each [-8,8], default0;
  output-only pre-shoulder balance. Rejected for diagnostic output rather than
  silently ignored, even when an explicitly supplied value is zero.
- Existing `--view-ev` [-16,16] and `--view-exponent` >0..4 apply to the selected
  output view. They remain authored output parameters, not scanner calibration.

Unknown, duplicate, missing, nonfinite, out-of-range or incompatible controls
fail before RAW decode with structured stderr errors. A model/profile that cannot
support a unique inverse fails before decode as well.

## Report Additions

Existing report schema 1 is extended with selected output view, output RGB balance,
effective output space, output calibration status, common-neutral-curve definition
and inverse table bytes. Material/source/profile/tail fields remain explicit.
`diagnostic_neutral_wedge` now uses the selected view rather than always calling
the old diagnostic inversion. The six levels and relative channel spread retain
their documented definitions.

`diagnostic_colored_wedge` reports six declared ProPhoto input patches across
-6,-2,0,+2,+6 exposure stops. Film/view/coupling settings apply. Each item records
positive effective ProPhoto, signed-cube-root OKLab before gamut mapping, chroma
and hue in radians (hue is not reliable for near-zero chroma). This is a trajectory
diagnostic, not calibrated color error. The patch RGB values are defined in the
CLI source and held fixed, not fitted from either NEF. Base patches before the
reported exposure multiplier are:

| Patch | Effective ProPhoto RGB |
| --- | --- |
| 0 | [0.18, 0.018, 0.009] |
| 1 | [0.018, 0.18, 0.009] |
| 2 | [0.009, 0.018, 0.18] |
| 3 | [0.18, 0.18, 0.009] |
| 4 | [0.009, 0.18, 0.18] |
| 5 | [0.18, 0.009, 0.18] |

The PNG retains the existing 16-bit sRGB encoding and no embedded ICC profile;
the adjacent report declares its interpretation. These runs are not downstream
ICC/color-managed scanner validation.

`material_fingerprint_fnv1a64` is a decimal STRING to avoid JSON integer precision
loss. It hashes each pixel in row-major order, channel R/G/B, appending density
float bits, transmittance float bits, then separate image-density double bits.
Each word is zero-extended to 64 bits and appended as eight little-endian bytes
to FNV-1a64. This reproducibility check is noncryptographic; tail/floor counts and
source metadata must also match. It is not proof of physical accuracy or file
integrity against adversarial changes.

The material/view timer includes pixel QA and fingerprinting. Table construction
occurs before RAW decode and is excluded from that timer. Neutral/colored wedges
are evaluated after image encoding. Do not compare these timings with historical
runs as isolated core benchmarks. This is still serial research preview, not a
full-resolution export or slider-speed claim.
