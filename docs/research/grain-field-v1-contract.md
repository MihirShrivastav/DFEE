# Grain Field V1: Research Contract

2026-11-24. TEX-01A. **Enabled by explicit user acceptance**: the initial extraction
passes exact fixture parity but misses one fixed warm timing gate by 0.0984 ms.
The user accepted that measured difference and requested enabling the candidate.
The original failed benchmark and thresholds remain unchanged; see the
[result](2026-11-24-grain-field-result.md). Installer packaging is a separate step.
Implementation reference: `e11ecc5`.

TEX-01D update: the separate structure option now defaults ON after user-approved
integration and explicit timing acceptance. The parity statements in this original
extraction contract describe STRUCTURE=OFF. Default grain appearance intentionally
uses the improved fine/coarse model and area-sampled preview; seed policy remains
legacy. See [current integration](2026-11-24-grain-integration.md).

## Build Boundary

`DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT` is a CMake BOOL, default ON, propagated as a
public 0/1 compile definition. The normal native and Qt desktop build uses the
reusable field implementation. Both legacy seeds (including print-stock
coupling and image-derived zero-seed fallback) and rendering are unchanged.

With the flag ON, `renderer.cpp` includes
`experiments/grain_field_candidate.inc` instead of the legacy grain function.
This reversible selection preserves the legacy OFF path without
duplicating active caches. It reuses existing renderer-private math; it is not a
standalone translation unit. No new runtime dependency, endpoint, desktop control
or default pipeline-version migration. Header and library must use the SAME flag;
link through CMake `dfee_core` to inherit it. Source analysis/profiles remain intact.

## Core API (Material Policy Remains Explicit)

```cpp
GrainField FilmRenderer::prepare_filmic_grain_field(
    int full_width, int full_height,
    const GrainFieldIdentity& identity, const MaterialEffectsPlan& effects) const;
Image FilmRenderer::apply_filmic_grain_region(
    const Image& rgb, const GrainField& field,
    int origin_x, int origin_y, const MaterialEffectsPlan& effects) const;
GrainField FilmRenderer::project_filmic_grain_field(
    const GrainField& source, int view_width, int view_height) const;
```

`GrainField` is a shared immutable handle. `sample(x,y)` returns three noise
values in ORIGINAL full-frame integer coordinates, not final color/negative
density. `info()` returns full dimensions, policy/source/seed, resolved RNG seed,
unique plane bytes, tiled status and whether that handle came from a cache hit.
`shares_storage_with(other)` compares buffer-owner identity, not pixel equality.
Empty handles, invalid sample/ROI geometry and nonfinite/unquantizable shape
parameters throw `std::invalid_argument`; explicit ROI shape must match its field.

- Legacy policy preserves the seed verbatim, including zero; the existing shipping
  wrapper resolves zero from the image BEFORE preparing the field. Source ID is
  metadata/cache identity; the wrapper supplies zero. There is no seed migration.
- Material policy requires explicit nonzero 64-bit `source_id` and 32-bit `seed`.
  Resolve with FNV-1a32 starting 2166136261: eight source-ID bytes, then four seed
  bytes, least-significant byte first, multiplier 16777619. Replace resolved zero
  with one. The original generator then uses its unchanged RNG salts.
  Caller owns a stable material/source identity, including stock identity if needed.
  This is deterministic, not a cryptographic/unique-identity guarantee.
- No print stock, output curve, viewing mode or rendered pixels are inputs to the
  material identity. `effects.grain_seed` is ignored by this explicit-identity API;
  the legacy wrapper instead explicitly passes its resolved seed. Amplitude and
  PGI/output-related changes do not reseed the field.
- Both policies preserve original shape-key quantization to 0.001 (size, roughness,
  chroma, clumpiness, micro-grit, layer correlation). This preserves the historical
  cache behavior, not a claim of exact parameter distinction within a quantization
  bucket. Clumpiness/micro-grit retain their previous implementation status; no
  new particle/noise law or stock calibration is introduced.
- Width controls the original frame-referred grain scale. ROIs must use a field
  prepared for the ORIGINAL frame dimensions; no crop-width regeneration. Only
  1:1 integer coordinates are supported by the region primitive. TEX-01D adds the
  whole-frame projection below; arbitrary zoom/crop projection is not implemented.

### TEX-01D Whole-Frame Projection

The additive `project_filmic_grain_field` API box-integrates the actual prepared
field over positive, non-enlarged view dimensions. Same-size calls share source
storage. Reduced fields use view-pixel coordinates and do not renormalize away
the variance reduction. Periodic source tiles are integrated with fractional edges
without allocating full-source planes. The existing density renderer uses measured
projected channel variances for its log-normal compensation. This is not exact
integration of the subsequent nonlinear RGB rendering.

One last-projection cache per calling thread weakly identifies the source and
retains up to three view float planes; it does not pin an obsolete source field.
One transient double tile integral is used at a time.
These are EXTRA to the source-only bounds below. Experimental session preview
uses projection only with the structure flag ON. Structure OFF retains the legacy
appearance/references. See [integration scope, commands and evidence](2026-11-24-grain-integration.md).

## Ownership And Cost

One cache entry per calling thread, just as before; fields share read-only planes
through one `shared_ptr<const GrainFieldData>`. Mono aliases R/G/B and unique
storage counts each data allocation once. Color has three planes per octave.
Tile A max 2048, tile B 1728 on tiled axes only; filtering and draw order unchanged.
Maximum plane capacities: mono 28721152 bytes, color 86163456 bytes, per cached
square-tile field, NOT total process/export memory.

Holding a field after cache replacement intentionally retains its OLD planes.
Callers must release unneeded handles; the cache cardinality is not a global
memory cap on arbitrarily many retained handles or calling threads. A default
shipping render adds no second field cache, full-size noise buffer or plane clone.
Noise-generation temporaries and previous cache live during replacement as before.
No per-pixel logging or new thread pool. Info/assay logs expose identity, geometry,
cache/storage and timing OUTSIDE pixel loops.

## Commands

Existing configured native build (explicit ON also updates an old cached OFF):

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R '^dfee_spatial_tests$' --output-on-failure
```

The full, single-use candidate run was:

```powershell
python cpp_engine/tools/grain_baseline.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_spatial_tests.exe --output cpp_engine/out/build/tex01a-extraction-20261124 --timeout-seconds 900 --compare-fixtures cpp_engine/out/build/tex01a-baseline-extended-20261124/fixtures --reference-report cpp_engine/out/build/tex01a-baseline-extended-20261124/report.json
```

It already FAILED qualification. Do not overwrite or silently repeat that run.
`--reference-report` adds fixed cold/warm p95, exact 24-fixture and cumulative
process-peak growth checks to the [existing runner](2026-11-24-grain-baseline-extended.md).
Comparison details persist even if qualification fails; native exit zero / completed
corpus alone is not a pass. Unique fields/replacement/thread memory are separate
audits. Seventeen baseline/comparison and six memory-runner unit tests exercise
validation, gate boundaries, invalid references and timeout/failure preservation.

Offline memory audit target: `dfee_grain_memory_assay 1|2`. Windows CSV fields are
`stage,threads,private_bytes,working_bytes,peak_working_bytes`, sampled at startup,
warm input/output+cache, cache replacement, cache-only after frame release, and
thread join. Both workers synchronize at each snapshot; caches stay live until
thread exit. An optional `DFEE_GRAIN_REFERENCE_LIBRARY=PATH_TO_OLD_CORE_LIB` creates
`dfee_grain_memory_reference`, linking the SAME assay source to the saved old core
and its normal dependency interfaces. This is a measurement tool, not CTest's
default workload or an application startup command. Always impose an external
timeout and check exit codes; no failed/partial CSV is a memory qualification.

The completed paired memory run used:

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON -DDFEE_GRAIN_REFERENCE_LIBRARY=D:/Codebases/DFEE/cpp_engine/out/build/tex01a-memory-reference/dfee_core.lib
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_grain_memory_assay dfee_grain_memory_reference --parallel 4
python cpp_engine/tools/grain_memory.py --reference cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_memory_reference.exe --candidate cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_memory_assay.exe --output cpp_engine/out/build/tex01a-memory-20261124 --timeout-seconds 900
python -m unittest discover -s tests -p 'test_grain_*runner.py' -v
```

The preserved reference library is an artifact from the PRE-extraction desktop
Release build. Do not substitute a newly built candidate library and call it a
reference. Both output directories above already exist and must not be overwritten.

Optional rollback to the original implementation, not the current default:

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=OFF -DDFEE_GRAIN_REFERENCE_LIBRARY=
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests --parallel 4
```

Qt desktop has its own CMake cache. Update an old cached OFF explicitly:

```powershell
cmake -S desktop -B desktop/out/build -DDFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=ON
cmake --build desktop/out/build --config Release --target DFEE --parallel 4
./desktop/out/build/Release/DFEE.exe
```

No new runtime controls are needed. Installer artifacts are not updated by these builds.
