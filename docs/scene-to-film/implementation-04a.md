# Implementation 04A: Pinned Forward Mapping Assay

Date: 2026-11-26. Branch: `scene-analysis-v2`.

## Decision And Scope

The approved existing Hanatos2025 forward mapper passes the fixed COL benchmark
gate. Continue to offline RAW/material diagnostics, not app promotion. No solver,
shipping dependency, rendering default or visual reference was changed.

The assay executes selected intact functions from spektrafilm commit
`3bb2c2d2801ff68b92019cf1dbcbb133d60832bc`, including its original compiled
Mitchell-Netravali interpolation. Optional sensitivity corrections are off.
The selective installer verifies source Git blob identities, records SHA256,
and retains both upstream license notices and its explicit research-only reuse
decision. Shipping licensing remains a separate gate.

## Dependency Contract

One shared, isolated Windows CPython 3.13 venv lives under the active build at
`research-python/film-reference-venv`. It does not expose system site-packages.
NumPy 2.4.6, SciPy 1.17.1, Numba 0.64.0 and llvmlite 0.46.0 are pinned together.
Every wheel has a verified SHA256; full pins are in
`tools/install_film_research_venv.py`. Pure Python Colour/opt_einsum packages reuse
the existing verified `research-python/mapping-reference-v1` target without copies.

The root cause of the earlier JIT failure was global NumPy 2.5.1 with Numba 0.64,
which supports NumPy below 2.5. Isolating the environment also exposed Colour's
`typing_extensions` dependency; it is now pinned explicitly. The mapper refuses
another interpreter or disabled JIT rather than silently falling back. Global
Python is unchanged. Optional Matplotlib plotting is not used by this numerical
assay; Colour's missing-plotting warning is not a skipped validation.

References: [Numba installation compatibility](https://numba.readthedocs.io/en/latest/user/installing.html),
[pinned upstream source](https://github.com/andreavolpato/spektrafilm/tree/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc),
[darktable spectral-data packaging](https://github.com/darktable-org/darktable-spektrafilm).

Installed venv: 436.68 MiB against its explicit 768 MiB dependency budget, separate
from generated research artifacts. Wheel scratch is on D: and removed after
installation. JIT cache is also under the active build on D:. The venv installer
permits verified additive lock extensions, but refuses changed existing pins or
an incomplete environment. No duplicate environments are created.

## Numerical Findings

Authoritative report:
`test-outputs/forward-mapping-jit-final-20261126/report.json`.

| D50 sensitivity scenario | Identity median / p95 EV | Candidate median / p95 EV |
| --- | --- | --- |
| Zero outside published plot | 0.27668 / 1.75743 | 0.12298 / 0.94686 |
| Endpoint decay stress | 0.27655 / 1.75110 | 0.11512 / 0.93837 |

Both pass the predeclared median improvement and non-regressing p95 gates.
All 48 held-out samples are supported in both D50 scenarios; there are no excluded
target records or nonpositive predictions. These tests retain the original 1 nm
targets and separately report the candidate's 5 nm integration approximation.
Other illuminants, families and individual patches remain in the report.

The maximum candidate error is still 2.25720 EV nominal and 2.18937 EV under tail
stress, with the red record most problematic. Passing this small synthetic corpus
does not establish camera radiometry, recovered spectra, photographic accuracy
or a uniquely correct film exposure. Unsupported lookup inputs remain explicit.

Across all six scenarios, compiled predictions differ from the earlier interpreted
assay by at most `6.66134e-16` in normalized record exposure. Exposure scaling from
-10 through +10 EV has zero measured relative error in the selected probes.
Five regression tests pass, including actual Numba nopython signatures, comparison
with the original interpolation body, boundary constants and invalid-domain
handling. No tests are skipped to accommodate the dependency conflict.

## Reproduction

From the repository root in PowerShell; each producer needs a new output child:

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/mapping-install-review --limit-mib 8 -- python tools/install_mapping_reference.py --output test-outputs/mapping-install-review
python tools/research_storage.py run --output test-outputs/film-venv-review --limit-mib 8 -- python tools/install_film_research_venv.py --output test-outputs/film-venv-review
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py -m unittest discover -s tests -p test_forward_mapping_reference.py -v
python tools/research_storage.py run --output test-outputs/mapping-jit-review --limit-mib 8 -- $py tools/forward_mapping_reference.py --output test-outputs/mapping-jit-review
python tools/research_storage.py status
```

Retain compact install/assay reports. Earlier failed-run manifests are historical
failures, not evidence of successful JIT validation. No new image exports were
generated for the dependency repair and compiled assay.

## Next Gate

Complete the separate material/readout slice and real-image review in
[mapping/readout review 01](mapping-readout-review-01.md). E100 must use its own
audited sensitivity, and unsupported inputs must not acquire invented color.
Do not claim the pending RAW image comparison or calibrated readout is complete.
