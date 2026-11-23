"""Isolated NUM-02 backend: same bounded first-difference spectral objective."""

import time

import numpy as np
import osqp
from scipy import sparse

import film_record_uncertainty as reference


SETTINGS = dict(eps_abs=1e-11, eps_rel=1e-11, polishing=True,
                adaptive_rho=True, adaptive_rho_interval=25, max_iter=20000,
                time_limit=10.0, verbose=False, warm_starting=True,
                rho=.1, scaling=10, check_termination=25,
                scaled_termination=False)
KKT_TOL = 1e-10


def configuration_settings(configuration):
    settings = dict(SETTINGS)
    if configuration == "n1b_six_corrections":
        settings["polish_refine_iter"] = 6
    elif configuration == "n1b_unpolished_control":
        settings["polishing"] = False
    elif configuration != "n1":
        raise ValueError(f"Unknown qualification configuration: {configuration}")
    return settings


def settings_snapshot(settings):
    result = {}
    for name in dir(settings):
        if name.startswith("_"):
            continue
        value = getattr(settings, name)
        if not callable(value):
            result[name] = value if isinstance(value, (bool, int, float)) else int(value)
    return result


def matrices(c):
    c = np.asarray(c, dtype=np.float64)
    if c.ndim != 2 or c.shape[0] != 3 or c.shape[1] < 3 or not np.isfinite(c).all():
        raise ValueError("Expected finite 3-by-N XYZ operator")
    n = c.shape[1]
    d = sparse.diags([-np.ones(n-1), np.ones(n-1)], [0, 1], shape=(n-1, n), format="csc")
    return (2 * d.T @ d).tocsc(), sparse.vstack([sparse.csc_matrix(c), sparse.eye(n)], format="csc")


def diagnostics(c, xyz, p, a, spectrum, dual):
    r, y = np.asarray(spectrum, dtype=float), np.asarray(dual, dtype=float)
    if y.shape != (a.shape[0],) or not np.isfinite(y).all():
        raise ValueError("Missing or nonfinite QP dual")
    result = reference.validate_spectrum(c, xyz, r)
    bound_dual = y[3:]
    # OSQP uses negative lower-bound and positive upper-bound multipliers.
    complementarity = np.maximum(np.maximum(bound_dual, 0) * np.abs(r-1),
                                 np.maximum(-bound_dual, 0) * np.abs(r))
    result.update(stationarity_abs_max=float(np.max(np.abs(p @ r + a.T @ y))),
                  complementarity_abs_max=float(np.max(complementarity)))
    return result


def require_valid(result):
    if not result["success"] or result["solver_status"] != 1:
        raise ValueError(f"QP not fully solved: {result['message']}")
    d = result["diagnostics"]
    if d["stationarity_abs_max"] > KKT_TOL or d["complementarity_abs_max"] > KKT_TOL:
        raise ValueError(f"Original-unit KKT gate failed: {d}")


class Workspace:
    """Reuse factorization structure, never a previous patch's answer or rho."""

    def __init__(self, c, configuration="n1"):
        started = time.perf_counter()
        self.requested_settings = configuration_settings(configuration)
        self.c = np.asarray(c, dtype=np.float64)
        self.p, self.a = matrices(self.c)
        self.n = self.c.shape[1]
        self.solver = osqp.OSQP(algebra="builtin")
        lower = np.zeros(self.n + 3)
        upper = np.concatenate([np.zeros(3), np.ones(self.n)])
        self.solver.setup(P=sparse.triu(self.p, format="csc"), q=np.zeros(self.n),
                          A=self.a, l=lower, u=upper, **self.requested_settings)
        self.effective_settings = settings_snapshot(self.solver.settings)
        self.setup_seconds = time.perf_counter() - started

    def solve(self, xyz):
        started, cpu = time.perf_counter(), time.process_time()
        xyz = np.asarray(xyz, dtype=np.float64)
        if xyz.shape != (3,) or not np.isfinite(xyz).all():
            raise ValueError("Expected finite XYZ triple")
        self.solver.update(l=np.concatenate([xyz, np.zeros(self.n)]),
                           u=np.concatenate([xyz, np.ones(self.n)]))
        self.solver.update_settings(rho=.1)
        self.solver.warm_start(x=np.full(self.n, .5), y=np.zeros(self.n+3))
        raw = self.solver.solve(raise_error=False)
        info = raw.info
        def serial_vector(values):
            if values is None:
                return None
            return [float(v) if np.isfinite(v) else None for v in values]

        # Reused workspaces can retain an earlier polishing status on failure.
        result = dict(success=info.status_val == 1, solver_status=int(info.status_val),
                      message=info.status, iterations=int(info.iter),
                      polish_status=int(info.status_polish), rho_updates=int(info.rho_updates),
                      polish_attempted=bool(self.effective_settings["polishing"] and info.status_val == 1),
                      seconds=time.perf_counter()-started, cpu_seconds=time.process_time()-cpu,
                      spectrum=serial_vector(raw.x), dual=serial_vector(raw.y))
        for name in ("prim_res", "dual_res", "obj_val", "setup_time", "solve_time", "update_time", "polish_time", "run_time"):
            value = float(getattr(info, name))
            result[name] = value if np.isfinite(value) else None
        # Validation happens in the parent AFTER the raw response has been flushed.
        return result


def validate_result(workspace, xyz, result):
    if not result["success"] or result["solver_status"] != 1:
        require_valid(result)
    result["diagnostics"] = diagnostics(workspace.c, xyz, workspace.p, workspace.a,
                                        result["spectrum"], result["dual"])
    require_valid(result)
    return result["diagnostics"]
