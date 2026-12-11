# Photo Switching: Initial Cache Opportunity

## Current Status

As of 2026-12-11, stale preview publication is guarded in the desktop app,
and fresh RAW decodes reload their development profiles. The recent-photo
cache remains **off by default** and is only available for research with
`DFEE_RESEARCH_RECENT_PHOTO_CACHE=1`. It is not approved as a production cache:
filesystem checks are not atomic snapshots, several profile and camera cases
remain untested, and its memory limit is not a process peak-memory limit.

The measurements below use local, uncommitted `test-outputs` artifacts and
read-only photos, which are not included in the repository. They are worker
completion times from scripted tests, not verified on-screen latency.

## Workload

Desktop Release build on AMD Ryzen 5 7535HS, offscreen UI, 1024-edge neutral
preview. A is `E:/new_raws/3071874357.arw`; B is
`E:/new_raws/0905196799.nef`. Source files are read-only. First run opens A,
then B -> A -> B -> A with five-second waits. Second run opens A three times,
then B three times. `UISCRIPT open` to `DFEE preview complete` is a log-clock
interval; it is not actual screen-presentation latency. Fixed waits mean this
is not a rapid-switch or cancellation test. Each case has only two revisits.

Results and manifests: `test-outputs/switch-baseline-20261210/` and
`test-outputs/switch-cache-hit-20261210/`. The desktop worker logs native
selection timing when `DFEE_PREVIEW_TIMINGS` is set. Run with:

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/NEW-SWITCH --limit-mib 30 -- powershell -NoProfile -File tools/desktop-preview-baseline.ps1 -Output test-outputs/NEW-SWITCH -InputPhoto E:/new_raws/3071874357.arw -SecondPhoto E:/new_raws/0905196799.nef -Script desktop/tests/ui/performance_switch.script
python tools/research_storage.py status
```

Substitute `performance_same_photo.script` and another new output directory for
the same-file cache-hit control.

## Observations

| Scenario | Open to worker preview complete | Native selection time |
| --- | --- | --- |
| A after B, two revisits | 3896 / 3951 ms | 3704 / 3772 ms |
| B after A, two switches | 2288 / 2043 ms | 2116 / 1892 ms |
| A reopened without switching | 232 / 203 ms | 71 / 49 ms |
| B reopened without switching | 213 / 223 ms | 47 / 53 ms |

The A revisit selection spent 3092-3170 ms in draft decode and 529-542 ms in
preview analysis. B's two switches spent 1315-1469 ms in draft decode and
515-583 ms in analysis. Same-file cache hits logged zero draft-decode time and
approximately 6-9 ms in analysis, but still rebuilt a 1024 raw preview JPEG
in 41-63 ms due to the cache's single-size behavior. Initial open timings,
other stock/effect settings and benchmark details are in the logs.

## Interpretation and limits

The existing same-file path demonstrates that reuse of already-decoded data and
analysis can avoid multiple seconds of work on these inputs. Comparing these
small samples suggests an *opportunity ceiling*, not a measured candidate
speedup: roughly 3.7 seconds for A and 1.8-2.1 seconds for B to worker preview
completion. A multi-photo cache would have its own lookup, validation, copying,
memory-pressure and scheduling costs. Exact visual parity, user interaction,
stale results, open/edit/stock behavior and actual screen presentation have not
been tested for such a candidate because none is implemented here.

The A/B and same-file runs are separate processes, not interleaved controlled
trials. OS filesystem caches, thermal behavior and other activity can affect the
numbers. These two RAWs are not representative of all cameras, DNG or TIFF,
and neutral previews do not establish the cost of re-rendering an edited stock.
Do not state these opportunity ceilings as delivered performance.

## Candidate Requirements

- Store a bounded number of recent photo decode/preview/analysis entries under
  a specified aggregate memory budget. Avoid a full-resolution cache by default.
- Invalidate using source identity and modification state, decode parameters,
  working profile/developer versions and geometry; protect against stale data
  and changes made while an entry is resident.
- Include all resident data in existing cache accounting and low-memory
  eviction. Preserve existing fallback behavior for unsupported inputs.
- Compare A -> B -> A with candidate off/on, identical edits, exact preview
  hashes and native selection timers; report actual peak memory and p50/p95
  over repeated alternating runs. Test file modification, photo switching
  while busy, undo, stock changes and preview/export correctness.

## Opt-In Candidate: Initial Result

`DFEE_RESEARCH_RECENT_PHOTO_CACHE=1` enables an experimental single-previous-photo
cache. It stores draft decode, preview, analysis and cached raw preview by move,
and checks source file modification time, size and requested color space before
reuse. The experiment is disabled when an explicit `DFEE_NATIVE_CACHE_BUDGET_MB`
is set. As of 2026-12-11, retained session buffers are accounted together and
the recent photo is dropped when their estimated total exceeds 256 MiB. This
is not a peak-process-memory limit: temporary buffers, allocator overhead and
thread-local grain fields are excluded. The experiment remains opt-in.

The experimental Windows path now also checks volume/file ID and filesystem
change time, and fails closed when those attributes cannot be obtained. Tests
cover cached and active TIFFs rewritten to the same size with their previous
last-write time restored. Other platforms currently do not retain a previous
photo through this experiment. These filesystem attributes are not a content
hash or an atomic snapshot: unusual filesystems, deliberately modified file
metadata, and concurrent writes remain limitations. See Microsoft's
[file identity](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information)
and [file change-time](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_basic_info)
documentation.

Profile freshness: the DCP developer now reloads its profile index, exposure
table and Adobe Color preset for fresh decodes. The experimental recent-photo
cache compares Windows file identity and change time for the exposure table,
Adobe Color files and discovered DCP files, including additions/removals. A
real-Sony-RAW regression changes an isolated exposure table while the photo is
cached and while active; both outputs match fresh sessions. It also checks DCP
profile discovery after adding/removing a test file. Evidence:
`test-outputs/recent-profile-discovery-20261211`. These checks are metadata-based,
not a cryptographic or atomic snapshot; concurrent changes and exceptional
filesystem behavior remain unqualified. Other developer configuration changes,
different cameras and XMP/DCP content changes require further coverage.

Desktop preview publication now checks the latest edit revision before
updating the image and its analysis. Photo opens have a separate revision for
metadata, before images and open errors. Scripted rapid switching with an
invalid intervening file and rapid edits passed with the cache off; with the
cache on an obsolete preview was discarded before the newest was published.
Evidence: `test-outputs/default-guard-switch-20261211`,
`test-outputs/default-guard-edits-20261211`, and
`test-outputs/recent-guarded-switch-20261211`. These are scripted UI checks,
not exhaustive concurrency or physical-display verification.

With profile checks enabled, the initial two-scan implementation spent
315-409 ms per revisit in `select_cache_session_state` on the Sony/Nikon pair.
Reusing the same dependency snapshot for both RAWs reduced that stage to
127-217 ms in a separate run; scripted-open-to-worker-completion revisits were
364-482 ms. All five preview hashes matched the earlier baseline. These are
single, non-interleaved runs, not controlled speedup or p95 estimates. Evidence:
`test-outputs/profile-guard-recent-20261211` and
`test-outputs/profile-guard-single-scan-20261211`.

One candidate A -> B -> A -> B -> A run on the same input pair produced:

| Revisit | Baseline open to worker completion | Candidate | Reduction |
| --- | ---: | ---: | ---: |
| A after B, first | 3896 ms | 222 ms | 94.3% |
| B after A | 2043 ms | 244 ms | 88.1% |
| A after B, second | 3951 ms | 218 ms | 94.5% |

The candidate's first visits still decoded normally; the three revisits logged
zero decode time and 6.7-9.5 ms for analysis. All five corresponding preview
JPEG SHA-256 hashes matched the earlier baseline run. Candidate evidence:
`test-outputs/switch-candidate-20261210/`. These are one non-interleaved trial,
neutral previews and worker completion times, not measured display latency or
results across a broad corpus. Peak memory and actual edited-stock behavior are
not measured. The candidate must stay opt-in until the remaining validation
requirements above, including profile changes and concurrency, have been met.

After aggregate accounting was added, another A-B-A-B-A run on the same Sony
and Nikon files had three revisit intervals of 264, 258 and 217 ms from scripted
open to worker completion. All five JPEG hashes matched the earlier baseline;
the script completed without failures. Evidence:
`test-outputs/recent-accounting-raw-20261211/desktop.log`. This is one more
non-interleaved run of neutral previews, not a p95, physical display latency,
edited-stock or peak-memory result. A focused synthetic test checks that the
reported total includes the retained photo and that an explicit budget clears
research caches: `test-outputs/recent-accounting-fixed-20261211`.
