# FilmLab Performance Research

This folder is the entry point for performance work on the
`perf/interactive-rendering` branch. The goal is responsive photo navigation and
editing while preserving the approved film appearance and full-quality exports.

- [Interactive rendering study](interactive-rendering-study.md): current system,
  external research, optimization options, risks and evaluation plan.
- [Photo-switch baseline](photo-switch-baseline.md): A -> B -> A measurements
  and the same-photo cache-hit opportunity ceiling.
- [Core optimization roadmap](core-optimization-roadmap.md): work order,
  measurement rules and release gates.
- [Post-film checkpoint candidate](post-film-checkpoint-candidate.md): opt-in
  reuse of the developed film image for downstream tone and colour edits.
- [Initial desktop baseline](../research/2026-12-10-desktop-responsiveness-baseline.md):
  recorded workload, timings and reproduction.
- [Parallel auto-scan candidate](../research/2026-12-10-parallel-scan-balance-candidate.md):
  opt-in experiment, results and release gates.

Treat reported measurements as observations on the stated machine and fixtures,
not performance guarantees. Do not rebaseline visual tests automatically.
