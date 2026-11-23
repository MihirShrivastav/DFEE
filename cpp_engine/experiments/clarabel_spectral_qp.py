"""Final offline NUM-02 backend, same bounded spectral quadratic objective."""

import time

import clarabel
import numpy as np
from scipy import sparse

import film_record_uncertainty as reference
import spectral_qp as original


CONFIGURATION = "n1c_clarabel"
SETTINGS = dict(max_iter=200, time_limit=10., max_threads=1,
                direct_solve_method="qdldl", verbose=False,
                presolve_enable=False, chordal_decomposition_enable=False,
                tol_gap_abs=1e-12, tol_gap_rel=1e-12, tol_feas=1e-12,
                tol_infeas_abs=1e-12, tol_infeas_rel=1e-12, tol_ktratio=1e-12)


def settings_snapshot(settings):
    def serial(value):
        if isinstance(value, (list, tuple)):
            return [serial(v) for v in value]
        if value is None or isinstance(value, (bool, str, int, float)):
            return value
        raise TypeError(f"Unsupported effective setting: {type(value).__name__}")
    return {name: serial(getattr(settings, name)) for name in dir(settings)
            if not name.startswith("_") and not callable(getattr(settings, name))}


def diagnostics(c, xyz, p, spectrum, dual):
    r, y = np.asarray(spectrum, dtype=float), np.asarray(dual, dtype=float)
    n = c.shape[1]
    if y.shape != (3+2*n,) or not np.isfinite(y).all():
        raise ValueError("Missing/nonfinite cone duals")
    result = reference.validate_spectrum(c, xyz, r)
    lower, upper = y[3:3+n], y[3+n:]
    result.update(stationarity_abs_max=float(np.max(np.abs(p @ r + c.T @ y[:3] - lower + upper))),
                  complementarity_abs_max=float(max(np.max(np.abs(lower*r)), np.max(np.abs(upper*(1-r))))),
                  dual_negativity=float(max(0., -lower.min(), -upper.min())))
    if not all(np.isfinite(value) for value in result.values()):
        raise ValueError("Nonfinite independent cone diagnostic")
    return result


def require_valid(result):
    if not result["success"] or result["solver_status"] != "Solved":
        raise ValueError(f"Cone QP not fully solved: {result['message']}")
    slack = np.asarray(result.get("slack"), dtype=float)
    if slack.shape != (3+2*len(result["spectrum"]),) or not np.isfinite(slack).all():
        raise ValueError("Missing/nonfinite or wrong-shape returned slack")
    d = result["diagnostics"]
    if any(d[name] > original.KKT_TOL for name in
           ("stationarity_abs_max", "complementarity_abs_max", "dual_negativity")):
        raise ValueError(f"Original-unit cone KKT gate failed: {d}")


class Workspace:
    def __init__(self, c, configuration=CONFIGURATION):
        if configuration != CONFIGURATION:
            raise ValueError("Only the fixed final Clarabel configuration is supported")
        started = time.perf_counter()
        self.c = np.asarray(c, dtype=np.float64)
        self.p, _ = original.matrices(self.c)
        self.n = self.c.shape[1]
        identity = sparse.eye(self.n, format="csc")
        self.a = sparse.vstack([sparse.csc_matrix(self.c), -identity, identity], format="csc")
        settings = clarabel.DefaultSettings()
        for name, value in SETTINGS.items():
            setattr(settings, name, value)
        self.solver = clarabel.DefaultSolver(sparse.triu(self.p, format="csc"), np.zeros(self.n),
            self.a, np.concatenate([np.zeros(3+self.n), np.ones(self.n)]),
            [clarabel.ZeroConeT(3), clarabel.NonnegativeConeT(2*self.n)], settings)
        self.effective_settings = settings_snapshot(self.solver.get_settings())
        self.setup_seconds = time.perf_counter()-started

    def solve(self, xyz):
        started, cpu = time.perf_counter(), time.process_time()
        xyz = np.asarray(xyz, dtype=np.float64)
        if xyz.shape != (3,) or not np.isfinite(xyz).all():
            raise ValueError("Expected finite XYZ triple")
        self.solver.update(b=np.concatenate([xyz, np.zeros(self.n), np.ones(self.n)]))
        raw = self.solver.solve()  # Pinned solver starts afresh on every call.

        def serial(values):
            return [float(v) if np.isfinite(v) else None for v in values]

        result = dict(backend="clarabel", success=raw.status == clarabel.SolverStatus.Solved,
                      solver_status=str(raw.status), message=str(raw.status), iterations=int(raw.iterations),
                      seconds=time.perf_counter()-started, cpu_seconds=time.process_time()-cpu,
                      spectrum=serial(raw.x), dual=serial(raw.z), slack=serial(raw.s))
        for name in ("solve_time", "obj_val", "obj_val_dual", "r_prim", "r_dual"):
            value = float(getattr(raw, name))
            result[name] = value if np.isfinite(value) else None
        return result
