#!/usr/bin/env bash
# Interactive latency benchmark: runs one desktop UI script offscreen with preview timings.
# Usage: tools/interactive-bench/run.sh <browse|browse_next|export|rapid|rotate|slider> <on|off> [tag]
#   on  = shipping defaults; off = every DFEE_RESEARCH_* optimization kill switch set to 0.
# Writes test-outputs/perfb-<tag>-<name>-<variant>/desktop.log; analyse with
#   python tools/interactive-bench/analyse.py <desktop.log>   (phase latencies)
#   python tools/interactive-bench/opens.py <desktop.log>     (open-to-shown per photo)
set -u
cd "$(dirname "$0")/../.."
name=$1; variant=$2; tag=${3:-$(date +%Y%m%d%H%M)}
out=test-outputs/perfb-$tag-$name-$variant
if [ "$variant" = off ]; then
  export DFEE_RESEARCH_GEOMETRY_CHECKPOINT=0 DFEE_RESEARCH_GEOMETRY_FAST_DISPATCH=0 DFEE_RESEARCH_POST_FILM_CHECKPOINT=0 \
    DFEE_RESEARCH_RECENT_PHOTO_CACHE=0 DFEE_RESEARCH_PARALLEL_SCAN_BALANCE=0 DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING=0 \
    DFEE_RESEARCH_SKIP_OBSOLETE_OPEN=0 \
    DFEE_RESEARCH_PUBLISH_INTERMEDIATE=0 DFEE_RESEARCH_PREVIEW_THROTTLE=0 DFEE_RESEARCH_TILE_HOLD=0 \
    DFEE_RESEARCH_CANCEL_OPEN=0 DFEE_RESEARCH_PREFETCH_NEXT=0
fi
python tools/research_storage.py run --output "$out" --limit-mib 40 -- powershell -NoProfile -File tools/desktop-preview-baseline.ps1 \
  -Output "$out" -InputPhoto E:/new_raws/3071874357.arw -Script "desktop/tests/ui/perf_bench_$name.script"
echo "$name $variant exit=$? log=$out/desktop.log"
