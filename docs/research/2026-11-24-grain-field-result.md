# TEX-01A Grain Field: Qualification Stop

2026-11-24. Branch `scene-analysis-v2`. **Implemented, UNQUALIFIED, default OFF**.
Implementation, isolation, assays and tests: `e11ecc5`.
The [API/build contract](grain-field-v1-contract.md) documents research use only.

## Implementation

Extracted original noise preparation/cache into an immutable shared field with
explicit legacy/material identity, full-frame dimensions and integer-coordinate
sampling. The original noise law, RNG draw order, disc filters, normalization,
roughness, chroma correlation, tile dimensions and amplitude math are retained.
Material identity excludes print/output-derived seeding; legacy remains unchanged.
Full-frame application and same-scale ROI use the SAME fields, not a new crop-width
generation. No physical noise model, negative-density adapter or arbitrary zoom.

New throwing native tests pass: small/tiled mono and color, exact full-vs-ROI
output across both tile periods, cache hits with shared buffers, single-entry
eviction/rebuild, held-field lifetime, exact unique plane capacities, material
identity independence, invalid geometry/overflow/shape rejection, and deterministic
separate calling-thread caches whose held handles survive thread exit.

## Full Fixed Qualification: FAILED

ONE full candidate run, same 900-second allowance, one OpenCV/OpenMP thread,
unchanged eight-case corpus and 10 cold / 30 warm samples per case. Native completed
in 179.7347 seconds; parent including independent validation 182.1822 seconds.
All 344 rows, 24 floats, 80 cold and 240 warm calls completed. ALL 24 exact float
fixture SHA-256 hashes match the completed legacy baseline; all grain-off and
warm/cold determinism checks pass.

Fifteen of sixteen cold/warm timing gates pass. The failing case is 512x512 mono
warm p95: reference 22.6660 ms, allowed max(1.05*reference, reference+1ms) =
23.7993 ms, candidate 23.8977 ms. Excess 0.0984 ms; measured reference-relative
increase ~5.436%. It narrowly exceeds the FIXED gate. It is NOT treated as success
or a proven sustained app slowdown; a single host measurement cannot separate
measurement noise from wrapper/region overhead. No causal optimization claim.

All eight cold cases and the other seven warm cases pass. Largest color warm
p95 903.0609 vs baseline 972.0203 ms, but that observation does not override the
failed small-case gate or establish a general speedup. Overall cumulative process
peak grew 57344 bytes (396083200 -> 396140544), within 2 MiB; it alone is not a
unique-storage/replacement/thread memory measurement.

Evidence: ignored `cpp_engine/out/build/tex01a-extraction-20261124/`, preserving
exact fixture files and logs. Report SHA-256:
`f8182cd859ff72eb012ad2370e9425370bf76c8b7e2b65ddfb91ed111d5ec6fa`.
It records native success but top-level status `failed` and each comparison gate;
the parent returns exit 1. Reference report hash is the frozen completed baseline
recorded in [the extended-baseline result](2026-11-24-grain-baseline-extended.md).

## Stop Rule And Shipping Boundary

The primary gate failure activates the approved stop rule. NO retuning, retries,
tolerance changes or alternate warm/cold counts were made to force acceptance.
The failed implementation is quarantined in an opt-in include, enabled only by
`DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON`. Default native/desktop core compiles the
original grain function; no duplicate active cache or application dispatch change.
The earlier halation fixes remain. Do not silently enable this in beta builds.

The post-result source move adds only compile-time isolation, not a changed noise
model or a second candidate benchmark. Functional regression/memory audits may
still finish; they do NOT reverse the failed timing verdict.

## Matched Memory And Functional Verification

Completed matched memory audit: same legacy-only assay source linked separately to
the pre-extraction desktop Release core and candidate core. Snapshot one/two
calling-thread caches through replacement, frame release and thread exit, then
compare matched private/resident/cumulative peak with unchanged 2 MiB allowance.
Reference library was preserved before rebuilding desktop; its SHA-256 is
`cc5389546acc608e173e99ffd40f479c2cafee6a19c342e1f1695d7bbc2882c4`.
This source-compatible ABI uses only the old Image/FilmRenderer API, not new field
symbols. Both use the existing Release MSVC/OpenCV/OpenMP toolchain and one compute
thread per calling thread. All four processes return zero; total audit 8.05 seconds.

| Calling Threads | Cache-Only Private Growth | Replacement Peak Working-Set Growth |
| --- | ---: | ---: |
| 1 | 90112 bytes | 28672 bytes |
| 2 | 200704 bytes | -647168 bytes |

Every matched startup/warm/replacement/cache-only/joined private, resident and
peak measurement is within the fixed 2097152-byte growth allowance. Negative growth
is an observation, not a memory optimization claim. Plane-capacity tests count mono
aliases once and both octaves: at the large case mono 28721152 and color 86163456
bytes. Held fields intentionally retain their planes; cache cardinality does NOT
bound memory for arbitrary retained handles or thread counts.

Ignored audit artifact: `cpp_engine/out/build/tex01a-memory-20261124/`, with old/new
CSV and stderr logs, executable hashes and report SHA-256:
`a4fe1432c9f83d941f4bc2c9d0089865e142b2d9cb13816b84db832b1049f61b`.
The audit runner enforces an external 900-second total deadline and persists failed
cases, rather than inferring success from a partial CSV or exit zero alone.

Candidate isolated build: all nine Release CTests pass (20.44 seconds), plus
scoped Debug `dfee_spatial_tests` (25.91 seconds). Seventeen baseline/comparison and
six memory-runner contract tests pass (23 total, 0.636 seconds). No full Debug
pass is claimed; legacy TEST-01 remains separate. No assertion or acceptance gate
was weakened. Native CMake restored OFF with reference-library cache cleared;
all nine DEFAULT Release CTests pass too (16.44 seconds). Desktop's independent
CMake cache is confirmed OFF and the Qt desktop Release `DFEE` rebuild succeeds.
Existing MSVC getenv/nodiscard and optional Qt Vulkan/QML policy warnings were not
suppressed. No new desktop visual/RAW export assay is claimed by this build-only
check, and no installer was rebuilt. The executable retains the original grain
path and prior halation corrections. Both native and desktop caches are left OFF.
Memory/functional success does NOT reverse the timing failure.

## Next Review

Review timing reliability and the small-case overhead boundary before proposing
any further optimization or measurement revision. Do not repeatedly rerun until
a passing sample appears. Preserve the exact candidate and failed evidence. No
material-density adapter or grain appearance change should be built on a silently
accepted candidate; spectral recovery remains PARKED.
