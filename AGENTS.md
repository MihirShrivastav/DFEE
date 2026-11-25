# Research Before Reinvention

- For engineering problems with established techniques, research online before
  choosing or implementing a solution. Prefer official documentation, maintained
  implementations and primary research; also inspect the existing codebase.
- Prefer existing library capabilities or established algorithms over custom
  solvers. Check integration assumptions, correctness, licensing and CPU/memory
  costs rather than assuming a published method is a drop-in replacement.
- Record relevant sources and the reuse decision. If existing approaches are
  unsuitable, document the concrete gap and tradeoffs before proposing custom
  work. A novel solver requires explicit user review and approval; it is not the
  default next step for a known problem.

# Research Artifact Storage

These rules supplement the user's engineering instructions.

- Keep the active native build at `cpp_engine/out/build/windows-msvc-vcpkg` and the
  active desktop build. Do not clone build trees, dependency environments, or RAW
  fixture collections for each benchmark. Reference read-only source photos.
- Research artifacts have a 1 GiB aggregate budget, with at least 5 GiB free on the
  destination volume. Default to compact JSON reports and a few useful crops.
  Full-resolution exports and intermediate dumps require a specific validation
  need and an explicit artifact budget. These are storage limits, not runtime limits.
- Launch research producers through `tools/research_storage.py run --output ... -- COMMAND`.
  Use a new child of `test-outputs`; do not spill onto C: when D: is low. Use
  `--limit-mib 512` only when deliberately retaining large evidence. Run the
  `status` command before and after a research session.
- The exposure audit is reports-only by default. `--dump-evidence` is opt-in.
  Never automatically rebaseline visual references to accept a candidate.
- After review, remove regenerable bulk files, retaining metrics, commands and
  selected comparisons. `tools/clean-research-artifacts.ps1` is dry-run by default;
  inspect its plan before `-Apply`. Do not broaden its ownership allowlist casually.
- Never delete user-supplied photos, `E:/new_raws`, committed fixtures/goldens,
  catalogs, presets, source files, or active builds to make space. Never recursively
  follow a junction/symlink during cleanup. Validate resolved targets first.
- Document pruned evidence so a historical report is not mistaken for currently
  available raw maps. Do not recreate purged benchmark collections without need.
