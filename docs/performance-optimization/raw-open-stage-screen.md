# RAW Open Stage Screen

## Method

On the existing Windows Release build and Ryzen 5 7535HS, run the native session
test executable with `--raw-open-benchmark OUTPUT SOURCE` through the research
storage guard. Three sequential iterations per source separately time metadata
reading, DCP draft decoding, DCP development including its own decode, and the
app's full draft decode/development path. Each operation reopens the same file;
the OS file cache and process-level profile cache can warm, and the fixed order
is not a cold-disk benchmark. These are overlapping measurements from separate
calls, not additive stages or input-to-display timings. No image-output parity
claim or optimization is implied.

## Results

| Read-only source | Metadata range | Draft decode range | DCP develop including decode | App draft path |
| --- | ---: | ---: | ---: | ---: |
| `E:/new_raws/3071874357.arw` | 0.9-11.2 ms | 2284-2558 ms | 2776-3302 ms | 3003-3138 ms |
| `E:/new_raws/0905196799.nef` | 0.7-2.7 ms | 548-642 ms | 727-771 ms | 845-885 ms |

Evidence: `test-outputs/raw-open-sony2-20261211/timings.csv` and
`test-outputs/raw-open-nikon-20261211/timings.csv`. Three iterations and two
sources are a screening sample, not representative p95 estimates.

## Direct Decoder Timings

Follow-up instrumentation times `LibRaw::unpack` and `dcraw_process` inside
the same DCP draft decode call; both are included in total draft decode. Three
sequential runs per file have the same warm-cache limitations described above.
The instrumentation reads a monotonic clock without changing decoder settings.

| Source | Unpack | LibRaw processing | Total draft decode |
| --- | ---: | ---: | ---: |
| Sony `3071874357.arw` | 1558-1660 ms | 364-496 ms | 2176-2446 ms |
| Nikon `0905196799.nef` | 556-641 ms | 155-182 ms | 822-888 ms |
| DNG `0481027099.dng` | 1703-1793 ms | 452-529 ms | 2433-2519 ms |

The DNG result is one file, not a general characterization of the format.
Evidence: `test-outputs/raw-breakdown-sony-20261211`,
`test-outputs/raw-breakdown-nikon-20261211`, and
`test-outputs/raw-breakdown-dng-20261211`.

## Decision

The duplicate metadata open is measurable but small relative to decoding in
this screen. Do not restructure decoder ownership solely to remove it. Next
inspect the draft data conversion and DCP stages; compare more files and formats.
A faster decode
configuration or alternative decoder must preserve camera coverage, color and
preview/export behavior before use. The app already requests LibRaw half-size
draft processing; see [LibRaw output parameters](https://www.libraw.org/docs/API-datastruct-eng.html).

## Unpacker Investigation

The actual linked library reports `0.23.0-Snapshot202611` and capabilities
`64`, the zlib capability; RawSpeed v1/v3 and DNG SDK capability bits are not
set. The three inspected inputs use different native unpackers:

| Input | Camera | LibRaw unpacker |
| --- | --- | --- |
| Sony ARW | ILCE-7CR | `sony_ljpeg_load_raw()` |
| Nikon NEF | Z5 II | `nikon_load_raw()` |
| Leica DNG | M11-P | `lossless_dng_load_raw()` |

All three returned zero LibRaw process warnings after unpacking. Inspection used
`dfee_session_tests --raw-decoder-info SOURCE` under the storage guard; the
numeric capability flags are defined by the installed LibRaw headers. The
diagnostic reports the selected LibRaw decoder and warnings, not a comparison
against an alternative implementation.

LibRaw's [changelog](https://github.com/LibRaw/LibRaw/blob/master/Changelog.txt)
describes optional RawSpeed v3 support for several decoder families, including
compressed Nikon and lossless DNG. Its [RawSpeed integration notes](https://github.com/LibRaw/LibRaw/blob/master/README.RawSpeed.txt)
warn that some Sony results differ between implementations. A decoder family
being listed does not establish that these particular files are supported or
that their sensor values agree. The upstream [vcpkg manifest](https://github.com/microsoft/vcpkg/blob/master/ports/libraw/vcpkg.json)
does not expose RawSpeed as a feature, so this is not a runtime switch in the
current build. RawSpeed integration, version compatibility, licensing, camera
coverage, sensor values and metadata need an isolated qualification before any
production dependency change. No speedup is measured for it here.

For revisits, the opt-in recent-photo cache bypasses unpacking completely;
see [photo-switch evidence](photo-switch-baseline.md). This does not improve a
first open and still needs shared memory accounting and complete invalidation.
