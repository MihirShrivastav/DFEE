"""Independent CURVE-01 metrology, called by the guarded Portra runner."""

import cv2
import numpy as np

from tools.character_foundation_reference import measure_trace
from tools.film_character_reference import write_png
from tools.halation_reference import save_json

SLOPES = {"gentle": 1.10, "standard": 1.25, "firm": 1.40}
CURVE_REVISION = 2


def candidate_knots(strength):
    if strength == "off":
        return []
    slope = SLOPES[strength]
    return [[-12,-12],[-8,-7.75],[-5,-4.65],[-2,.1-2*slope],[-1,.1-slope],
            [0,.1],[1,.1+slope],[2,.1+2*slope],[5,4.6],[8,7.76],[12,12]]


def reference_curve(knots, coordinates):
    # SciPy supplies PCHIP derivatives; only the documented native tail policy differs.
    from scipy.interpolate import CubicHermiteSpline, PchipInterpolator
    x = np.asarray(coordinates, dtype=np.float64)
    if not knots:
        return x.copy(), np.ones_like(x)
    k = np.asarray(knots, dtype=np.float64)
    pchip = PchipInterpolator(k[:,0], k[:,1], extrapolate=False)
    derivatives = pchip.derivative()(k[:,0])
    derivatives[[0,-1]] = 1.
    hermite = CubicHermiteSpline(k[:,0], k[:,1], derivatives, extrapolate=False)
    inside = np.clip(x, k[0,0], k[-1,0])
    values, slopes = hermite(inside), hermite.derivative()(inside)
    values = np.where(x < k[0,0], k[0,1]+x-k[0,0], values)
    values = np.where(x > k[-1,0], k[-1,1]+x-k[-1,0], values)
    slopes = np.where((x < k[0,0]) | (x > k[-1,0]), 1., slopes)
    return values, slopes


def verify_controls(controls):
    expected = {"identity", "portra800-authored-v3", *("curve01-"+s for s in ("off",*SLOPES))}
    if set(controls) != expected:
        raise ValueError("Incomplete curve controls")
    palette = controls["portra800-authored-v3"]["profile"]["zones_shadow_mid_highlight"]
    summaries = {}
    for name, control in controls.items():
        profile, samples = control["profile"], control["samples"]
        knots = profile["tone_ev_curve"]
        if name.startswith("curve01-"):
            strength = name.removeprefix("curve01-")
            if profile["id"] != f"authored:{name}.v{CURVE_REVISION}":
                raise ValueError("Wrong curve revision")
            if profile["zones_shadow_mid_highlight"] != palette:
                raise ValueError("Curve ablation changed palette")
            if not np.array_equal(np.asarray(knots), np.asarray(candidate_knots(strength))):
                raise ValueError("Curve candidate differs from declared knots")
        if control["tail_policy"] != "unit_slope_linear_extrapolation":
            raise ValueError("Unexpected curve tail policy")
        coordinates = np.array([s["input_ev"] for s in samples], np.float64)
        if not np.array_equal(coordinates, np.linspace(-16,16,257)):
            raise ValueError("Incomplete curve diagnostic grid")
        values = np.array([s["output_ev"] for s in samples])
        slopes = np.array([s["derivative"] for s in samples])
        numerical = np.array([s["finite_difference"] for s in samples])
        expected_values, expected_slopes = reference_curve(knots, coordinates)
        errors = {"value_vs_scipy": float(np.max(np.abs(values-expected_values))),
                  "derivative_vs_scipy": float(np.max(np.abs(slopes-expected_slopes))),
                  "derivative_vs_finite_difference": float(np.max(np.abs(slopes-numerical)))}
        if (not np.isfinite([*values,*slopes,*numerical]).all() or np.min(slopes) <= 0
                or np.any(np.diff(values) <= 0) or errors["value_vs_scipy"] > 2e-12
                or errors["derivative_vs_scipy"] > 2e-12
                or errors["derivative_vs_finite_difference"] > 2e-5):
            raise ValueError(f"Curve response verification failed: {name}: {errors}")
        if len(control["joins"]) != len(knots):
            raise ValueError("Missing curve join diagnostics")
        for knot, join in zip(knots,control["joins"]):
            if (join["input_ev"] != knot[0] or abs(join["value"]-knot[1]) > 1e-12
                    or abs(join["left_derivative"]-join["right_derivative"]) > 1e-6):
                raise ValueError("Curve knot/join mismatch")
        summaries[name] = {"maximum_errors": errors, "minimum_slope": float(np.min(slopes)),
            "extrema_scope": "257_point_grid_not_analytic_global_extrema",
            "maximum_slope": float(np.max(slopes)), "pivot_output_ev": float(values[128]),
            "pivot_slope": float(slopes[128]), "tail_slopes": [float(slopes[0]),float(slopes[-1])],
            "shadow_ev_minus4": float(values[96]), "highlight_ev_plus4": float(values[160])}
    return summaries


def curve_report(controls, view, readout, metrology, output):
    summaries = verify_controls(controls)
    import scipy
    report = {"schema": "dfee.curve-reference.v1", "evidence": "authored_not_stock_calibration",
        "candidate_revision": CURVE_REVISION,
        "scipy_version": scipy.__version__, "reference": "PCHIP_derivatives_then_CubicHermiteSpline_unit_endpoints_linear_tails",
        "all_numerical_controls_passed": True, "curves": {}}
    chart = np.full((810,960,3), .07, np.float32)
    colors = ((.6,.6,.6),(.7,.35,.8),(.9,.75,.35),(.3,.7,.95),(.2,.9,.5),(.95,.45,.25))
    for index, (name, control) in enumerate(controls.items()):
        rows, display_y, tone_y = [], [], []
        for sample in control["samples"]:
            measured, _ = measure_trace(sample,readout,0.,view,metrology)
            tone_view = view.render(np.array(sample["tone_only_output"],np.float32).reshape(1,1,3))[0,0]
            tone_measurement = metrology.measure(tone_view, display=True)
            rows.append({"input_ev": sample["input_ev"], "measurements": measured,
                         "tone_only_display": tone_measurement})
            display_y.append(measured["display"]["Y_D65"])
            tone_y.append(tone_measurement["Y_D65"])
        y = np.asarray(display_y)
        valid = y > 1e-12
        log_y = np.full_like(y,np.nan)
        log_y[valid] = np.log2(y[valid])
        composite = np.gradient(log_y,.125)
        summary = summaries[name]
        summary["display_logY_pivot_slope"] = float(composite[128])
        summary["tone_only_display_Y_at_pivot"] = tone_y[128]
        report["curves"][name] = {"profile": control["profile"], "summary": summary,
            "joins": control["joins"], "samples": rows,
            "composite_slope_semantics": "finite_difference_log2_display_linear_Y_per_input_EV_not_ACES_J_derivative"}
        ev = np.array([s["input_ev"] for s in control["samples"]])
        for band, (values, low, high) in enumerate((
                (np.array([s["output_ev"] for s in control["samples"]]),-8,8),
                (np.array([s["derivative"] for s in control["samples"]]),0,2),
                (log_y,-12,0))):
            mask = (ev >= -8) & (ev <= 8) & np.isfinite(values)
            x = 60+(ev[mask]+8)/16*870
            py = band*250+225-(np.clip(values[mask],low,high)-low)/(high-low)*185
            cv2.polylines(chart,[np.rint(np.column_stack((x,py))).astype(np.int32)],False,colors[index],1,cv2.LINE_AA)
        cv2.putText(chart,name.replace("portra800-authored-", ""),(60+index%3*300,772+index//3*22),
                    cv2.FONT_HERSHEY_SIMPLEX,.43,colors[index],1,cv2.LINE_AA)
    for band, title in enumerate(("Scene look output EV | input -8..+8", "Analytic slope dF/de | 0..2", "Composite display log2(Y) | -12..0")):
        cv2.putText(chart,title,(60,band*250+25),cv2.FONT_HERSHEY_SIMPLEX,.52,(.9,.9,.9),1,cv2.LINE_AA)
    save_json(output / "curve-diagnostics.json",report)
    write_png(output / "curve-diagnostics.png",chart)
    return {"schema": report["schema"], "all_numerical_controls_passed": True,
            "candidate_revision": CURVE_REVISION,
            "summaries": summaries, "visual_review": "pending"}


def sampling_diagnostic(material, shown, display):
    """Isolate viewing noncommutation; not full-resolution film equivalence."""
    height,width = material.shape[:2]
    scale = 768/max(width,height)
    size = (round(width*scale),round(height*scale))
    reduced = cv2.resize(material,size,interpolation=cv2.INTER_AREA)
    before_view = display(reduced)
    after_view = cv2.resize(shown,size,interpolation=cv2.INTER_AREA)
    difference = np.abs(before_view-after_view)
    report = {"source_wh": [width,height], "comparison_wh": list(size),
        "scope": "AREA_material_then_view_vs_view_then_AREA_encoded_RGB_not_full_pipeline_equivalence",
        "encoded_RGB_mae": float(np.mean(difference)), "encoded_RGB_max": float(np.max(difference)),
        "encoded_RGB_p99": float(np.quantile(difference,.99)),
        "mean_material_RGB_before": np.mean(material,axis=(0,1),dtype=np.float64).tolist(),
        "mean_material_RGB_after": np.mean(reduced,axis=(0,1),dtype=np.float64).tolist()}
    return report,np.concatenate((before_view,after_view,np.minimum(difference*8,1)),axis=1)
