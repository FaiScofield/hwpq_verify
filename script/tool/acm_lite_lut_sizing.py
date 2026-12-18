"""
ACM_LITE LUT length sizing study.

Implements the LUT-domain experiments of
``doc/RKPQ_ACM_Lite_Design_Scheme.md``:

* experiment 4 : gain-table H-axis curvature distribution
* experiment 1 : delta-table ``len_h`` and fine/coarse split
* experiment 2 : gain-table ``len_y`` / ``len_s``
* experiment 3 : gain-table ``len_hd``
* step 5.4     : ``GainVbyS`` usage statistics in existing configs

All error figures are raw LUT code errors unless stated otherwise. The
reference is a high-density table resampled from the same continuous curve,
so the measured error only reflects the candidate table length.

Usage:
    py -3 script/tool/acm_lite_lut_sizing.py --all
    py -3 script/tool/acm_lite_lut_sizing.py --quick
"""

import argparse
import glob
import json
import os
import sys

import numpy as np

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

FINE_SPAN = 60.0
COARSE_SPAN = 300.0

# Reference (ground truth) densities: see design doc 3.1.
REF_FINE, REF_COARSE = 60, 120          # len_h = 181
REF_LEN_AXIS = 64                       # len_y / len_s
REF_LEN_HD = 91

# Candidate ranges: design doc 1.4 / experiment 1-3.
LEN_H_CANDIDATES = [17, 21, 25, 29, 33, 37, 41, 49, 57, 65]
FINE_RATIO_CANDIDATES = [0.25, 0.3125, 0.375, 0.4375, 0.5]
LEN_AXIS_CANDIDATES = [4, 5, 6, 7, 8, 9, 10, 12, 14, 16]
LEN_HD_CANDIDATES = [8, 9, 11, 13, 15, 16, 17]

# Query grids.
HUE_QUERY = np.arange(0.0, 360.0, 0.5, dtype=np.float32)
AXIS_QUERY = np.linspace(0.0, 1.0, 33, dtype=np.float32)
HUE_QUERY_2D = np.arange(0.0, 360.0, 3.0, dtype=np.float32)


# ---------------------------------------------------------------------------
# Grid / interpolation helpers
# ---------------------------------------------------------------------------
def hue_grid(n_fine: int, n_coarse: int) -> np.ndarray:
    """Return the hue angles of a Lite partition grid including 360 deg."""
    fine = np.linspace(0.0, FINE_SPAN, n_fine + 1, dtype=np.float32)
    coarse = np.linspace(FINE_SPAN, 360.0, n_coarse + 1, dtype=np.float32)[1:]
    return np.concatenate([fine, coarse])


def idw_grid(n_hue: int) -> np.ndarray:
    """Return a uniform closed hue grid with ``n_hue`` points."""
    return np.linspace(0.0, 360.0, n_hue, dtype=np.float32)


def sample_closed(values: np.ndarray, grid: np.ndarray, query: np.ndarray) -> np.ndarray:
    """Piecewise-linear sample of a closed curve whose last point is 360 deg."""
    return np.interp(np.mod(query, 360.0), grid, values).astype(np.float32)


def bilinear(table: np.ndarray, axis_q: np.ndarray, hue_q: np.ndarray) -> np.ndarray:
    """Bilinear interpolation of a ``[axis, hue]`` table on a query mesh."""
    n_axis, n_hue = table.shape
    ua = np.clip(axis_q, 0.0, 1.0).astype(np.float32) * (n_axis - 1)
    ka0 = np.floor(ua).astype(np.int32)
    ka1 = np.minimum(ka0 + 1, n_axis - 1)
    fa = (ua - ka0).astype(np.float32)

    uh = np.mod(hue_q, 360.0) / 360.0 * (n_hue - 1)
    kh0 = np.floor(uh).astype(np.int32)
    kh1 = np.minimum(kh0 + 1, n_hue - 1)
    fh = (uh - kh0).astype(np.float32)

    a0 = table[ka0][:, kh0]
    a1 = table[ka0][:, kh1]
    b0 = table[ka1][:, kh0]
    b1 = table[ka1][:, kh1]
    top = a0 + (a1 - a0) * fh
    bot = b0 + (b1 - b0) * fh
    return (top + (bot - top) * fa[:, None]).astype(np.float32)


# ---------------------------------------------------------------------------
# Continuous curve sources
# ---------------------------------------------------------------------------
def curve_from_table(table) -> "callable":
    """Build a continuous closed curve from a legacy uniform table."""
    values = np.asarray(table, dtype=np.float32).copy()
    # Legacy tables may not close exactly; force the closing point so the
    # study only measures the effect of the candidate length.
    if values.size > 1:
        values[-1] = values[0]
    grid = np.linspace(0.0, 360.0, len(values), dtype=np.float32)

    def fn(h):
        return np.interp(np.mod(h, 360.0), grid, values).astype(np.float32)

    return fn


def gaussian_curve(center: float, fwhm: float, peak: float) -> "callable":
    """Closed Gaussian bump centred at ``center`` degrees."""
    sigma = max(1e-3, fwhm / 2.3548)

    def fn(h):
        d = np.mod(np.asarray(h, dtype=np.float32) - center + 180.0, 360.0) - 180.0
        return (peak * np.exp(-0.5 * (d / sigma) ** 2)).astype(np.float32)

    return fn


def multi_peak_curve(peaks) -> "callable":
    """Sum of Gaussian bumps given as ``(center, fwhm, peak)`` tuples."""

    def fn(h):
        out = np.zeros_like(np.asarray(h, dtype=np.float32))
        for center, fwhm, peak in peaks:
            out += gaussian_curve(center, fwhm, peak)(h)
        return out

    return fn


def step_curve(edge: float, low: float, high: float) -> "callable":
    """Closed step curve with a smooth 4-degree transition at ``edge``."""

    def fn(h):
        d = np.mod(np.asarray(h, dtype=np.float32) - edge + 180.0, 360.0) - 180.0
        t = np.clip(d / 4.0 + 0.5, 0.0, 1.0)
        return (low + (high - low) * t).astype(np.float32)

    return fn


def const_curve(value: float) -> "callable":
    """Constant curve (neutral baseline)."""

    def fn(h):
        return np.full_like(np.asarray(h, dtype=np.float32), value)

    return fn


def curve2d_from_table(table: np.ndarray) -> "callable":
    """Build a continuous ``f(axis, hue)`` from an existing 2D gain table."""
    table = np.asarray(table, dtype=np.float32).copy()
    # Lite requires a closed hue axis; legacy test ramps often end on a
    # different value, which would otherwise create a step at 0 deg.
    if table.shape[1] > 1:
        table[:, -1] = table[:, 0]
    n_axis, n_hue = table.shape
    axis_g = np.linspace(0.0, 1.0, n_axis, dtype=np.float32)
    hue_g = np.linspace(0.0, 360.0, n_hue, dtype=np.float32)

    def fn(axis_q, hue_q):
        aq = np.clip(np.asarray(axis_q, dtype=np.float32), 0.0, 1.0)
        hq = np.mod(np.asarray(hue_q, dtype=np.float32), 360.0)
        ua = aq * (n_axis - 1)
        ka0 = np.floor(ua).astype(np.int32)
        ka1 = np.minimum(ka0 + 1, n_axis - 1)
        fa = (ua - ka0).astype(np.float32)
        uh = hq / 360.0 * (n_hue - 1)
        kh0 = np.floor(uh).astype(np.int32)
        kh1 = np.minimum(kh0 + 1, n_hue - 1)
        fh = (uh - kh0).astype(np.float32)
        v00 = table[ka0, kh0]
        v01 = table[ka0, kh1]
        v10 = table[ka1, kh0]
        v11 = table[ka1, kh1]
        top = v00 + (v01 - v00) * fh
        bot = v10 + (v11 - v10) * fh
        return (top + (bot - top) * fa).astype(np.float32)

    return fn


def gain2d_gauss(axis_center: float, axis_width: float,
                 hue_center: float, hue_width: float, peak: float) -> "callable":
    """2D Gaussian bump used for synthetic hue-selective gain curves."""
    sigma_a = max(1e-3, axis_width)
    sigma_h = max(1e-3, hue_width / 2.3548)

    def fn(axis_q, hue_q):
        aq = np.asarray(axis_q, dtype=np.float32)
        hq = np.asarray(hue_q, dtype=np.float32)
        dh = np.mod(hq - hue_center + 180.0, 360.0) - 180.0
        return (peak * np.exp(-0.5 * (dh / sigma_h) ** 2)
                * np.exp(-0.5 * ((aq - axis_center) / sigma_a) ** 2)).astype(np.float32)

    return fn


# ---------------------------------------------------------------------------
# Config loading
# ---------------------------------------------------------------------------
def _iter_numeric_arrays(obj, path=""):
    """Yield ``(path, ndarray)`` for every flat numeric array in a JSON tree."""
    if isinstance(obj, dict):
        for key, val in obj.items():
            yield from _iter_numeric_arrays(val, f"{path}/{key}" if path else key)
    elif isinstance(obj, list):
        arr = np.asarray(obj)
        if arr.ndim == 1 and arr.size > 8 and np.issubdtype(arr.dtype, np.number):
            yield path, arr


def load_config_tables(path: str) -> dict:
    """Return the ``acmTable*`` arrays of one configuration file."""
    with open(path, "r", encoding="utf-8") as fp:
        data = json.load(fp)
    tables = {}
    for name, arr in _iter_numeric_arrays(data):
        key = name.rsplit("/", 1)[-1]
        if key.startswith("acmTable"):
            tables[key] = arr.astype(np.float32)
    return tables


def collect_config_tables(pattern: str = "data/*.json", extra_paths=None) -> dict:
    """Collect ``acmTable*`` arrays from every configuration in ``pattern``."""
    paths = sorted(glob.glob(os.path.join(_ROOT, pattern)))
    paths.extend(extra_paths or [])
    result = {}
    for path in paths:
        try:
            tables = load_config_tables(path)
        except (OSError, json.JSONDecodeError):
            continue
        name = os.path.basename(path)
        for key, arr in tables.items():
            result[f"{name}:{key}"] = arr
    return result


def infer_gain_table(arr: np.ndarray, axis_len: int) -> np.ndarray:
    """Reshape a flattened gain table, choosing the smoother of the two
    possible layouts (axis-first or hue-first)."""
    axis_first = arr.reshape(axis_len, -1)
    hue_first = arr.reshape(-1, axis_len).T

    def score(mat):
        return float(np.mean(np.abs(np.diff(mat, axis=1)))
                     + np.mean(np.abs(np.diff(mat, axis=0))))

    return axis_first if score(axis_first) <= score(hue_first) else hue_first


def reshape_gain(arr: np.ndarray, n_axis: int, n_hue: int) -> np.ndarray:
    """Reshape a flattened gain table, returning ``None`` on size mismatch."""
    if arr.size != n_axis * n_hue:
        return None
    return arr.reshape(n_axis, n_hue)


# ---------------------------------------------------------------------------
# Experiment 1: delta-table len_h and fine/coarse split
# ---------------------------------------------------------------------------
def build_delta_curves(configs: dict) -> dict:
    """Build the 1D delta curve set from configs and synthetic shapes."""
    curves = {}

    for key, arr in configs.items():
        if "acmTableDelta" not in key:
            continue
        # Legacy Y/S tables may use a 128-offset encoding; keep only shapes
        # whose neutral value is 0 to avoid a constant bias in the study.
        name = key.rsplit(":", 1)[-1]
        if "DeltaYbyH" in name and float(np.abs(np.median(arr))) > 64.0:
            continue
        if "DeltaSbyH" in name and float(np.abs(np.median(arr))) > 64.0:
            continue
        curves[key] = curve_from_table(arr)

    for center in (0.0, 60.0, 120.0, 180.0, 240.0, 300.0):
        for fwhm in (20.0, 60.0):
            for peak in (32.0, 64.0):
                curves[f"gauss_c{int(center)}_w{int(fwhm)}_p{int(peak)}"] = \
                    gaussian_curve(center, fwhm, peak)
    curves["multi_30_150"] = multi_peak_curve([(30.0, 30.0, 48.0), (150.0, 40.0, 32.0)])
    curves["step_30"] = step_curve(30.0, -48.0, 48.0)
    curves["step_60"] = step_curve(60.0, -48.0, 48.0)
    curves["zero"] = const_curve(0.0)
    return curves


def evaluate_delta_lengths(curves: dict) -> list:
    """Return one result row per ``(len_h, fine_ratio)`` candidate."""
    ref_grid = hue_grid(REF_FINE, REF_COARSE)
    rows = []
    for len_h in LEN_H_CANDIDATES:
        intervals = len_h - 1
        for ratio in FINE_RATIO_CANDIDATES:
            n_fine = int(round(intervals * ratio))
            n_coarse = intervals - n_fine
            if n_fine < 1 or n_coarse < 1:
                continue
            grid = hue_grid(n_fine, n_coarse)
            max_err = 0.0
            worst_name = ""
            step_err = 0.0
            rms_acc = 0.0
            count = 0
            for name, fn in curves.items():
                ref_vals = fn(ref_grid)
                cand_vals = fn(grid)
                ref_q = sample_closed(ref_vals, ref_grid, HUE_QUERY)
                cand_q = sample_closed(cand_vals, grid, HUE_QUERY)
                err = np.abs(cand_q - ref_q)
                err_max = float(err.max())
                if name.startswith("step"):
                    # Steps cannot be represented by any finite linear grid;
                    # report them separately instead of dominating the max.
                    step_err = max(step_err, err_max)
                    continue
                if err_max > max_err:
                    max_err = err_max
                    worst_name = name
                rms_acc += float(np.mean(err ** 2))
                count += 1
            rows.append({
                "len_h": len_h,
                "fine_ratio": ratio,
                "n_fine": n_fine,
                "n_coarse": n_coarse,
                "fine_step": FINE_SPAN / n_fine,
                "coarse_step": COARSE_SPAN / n_coarse,
                "max_err": max_err,
                "worst": worst_name,
                "rms_err": float(np.sqrt(rms_acc / max(1, count))),
                "step_err": step_err,
                "bits": 3 * len_h * 8,
            })
    return rows


# ---------------------------------------------------------------------------
# Experiment 2 / 3: gain-table axis lengths
# ---------------------------------------------------------------------------
def build_gain_curves(configs: dict) -> dict:
    """Build the 2D gain curve set from configs and synthetic shapes."""
    curves = {}
    # Configs store Y-axis tables as 9x17 and S-axis tables as 13x17.
    for key, arr in configs.items():
        name = key.rsplit(":", 1)[-1]
        if "Gain" not in name:
            continue
        if "GainHby" in name:
            continue  # GainHbyY / GainHbyS are removed on the Lite path
        if float(arr.min()) < -10.0 or float(arr.max()) > 128.0:
            continue  # signed encoded table, not the 127-neutral Lite format
        table = infer_gain_table(arr, 9 if name.endswith("byY") else 13)
        if float(np.abs(table - 127.0).max()) < 0.5:
            continue  # all-neutral table carries no shape information
        curves[key] = curve2d_from_table(table)

    for hue_c, hue_w, name in ((30.0, 30.0, "skin"), (120.0, 40.0, "green"), (220.0, 40.0, "sky")):
        for axis_c, axis_w in ((0.3, 0.15), (0.6, 0.2)):
            curves[f"gauss_{name}_a{int(axis_c * 100)}"] = gain2d_gauss(
                axis_c, axis_w, hue_c, hue_w, 64.0)
    curves["neutral"] = lambda a, h: np.zeros_like(
        np.asarray(a, dtype=np.float32) + np.asarray(h, dtype=np.float32))
    return curves


def _make_gain_table(fn, n_axis: int, n_hue: int) -> np.ndarray:
    """Sample a continuous gain function onto a ``[axis, hue]`` grid."""
    axis_g = np.linspace(0.0, 1.0, n_axis, dtype=np.float32)
    hue_g = idw_grid(n_hue)
    mesh_a, mesh_h = np.meshgrid(axis_g, hue_g, indexing="ij")
    return fn(mesh_a, mesh_h)


def evaluate_gain_axis_lengths(curves: dict, len_hd: int = 17) -> list:
    """Scan ``len_y`` / ``len_s`` with ``len_hd`` fixed (experiment 2)."""
    ref = {name: _make_gain_table(fn, REF_LEN_AXIS, REF_LEN_HD) for name, fn in curves.items()}
    rows = []
    for n_axis in LEN_AXIS_CANDIDATES:
        max_err = 0.0
        rms_acc = 0.0
        errors = []
        count = 0
        worst = ""
        for name, fn in curves.items():
            cand = _make_gain_table(fn, n_axis, len_hd)
            ref_q = bilinear(ref[name], AXIS_QUERY, HUE_QUERY_2D)
            cand_q = bilinear(cand, AXIS_QUERY, HUE_QUERY_2D)
            err = np.abs(cand_q - ref_q)
            errors.append(err.ravel())
            err_max = float(err.max())
            if err_max > max_err:
                max_err = err_max
                worst = name
            rms_acc += float(np.mean(err ** 2))
            count += 1
        rows.append({
            "len_axis": n_axis,
            "len_hd": len_hd,
            "max_err": max_err,
            "worst": worst,
            "p95_err": float(np.percentile(np.concatenate(errors), 95)),
            "rms_err": float(np.sqrt(rms_acc / max(1, count))),
        })
    return rows


def evaluate_gain_hue_lengths(curves: dict, len_y: int = 9, len_s: int = 8) -> list:
    """Scan ``len_hd`` with ``len_y`` / ``len_s`` fixed (experiment 3)."""
    ref = {name: _make_gain_table(fn, REF_LEN_AXIS, REF_LEN_HD) for name, fn in curves.items()}
    rows = []
    for n_hue in LEN_HD_CANDIDATES:
        max_err = 0.0
        rms_acc = 0.0
        errors = []
        count = 0
        worst = ""
        for name, fn in curves.items():
            cand = _make_gain_table(fn, max(len_y, len_s), n_hue)
            ref_q = bilinear(ref[name], AXIS_QUERY, HUE_QUERY_2D)
            cand_q = bilinear(cand, AXIS_QUERY, HUE_QUERY_2D)
            err = np.abs(cand_q - ref_q)
            errors.append(err.ravel())
            err_max = float(err.max())
            if err_max > max_err:
                max_err = err_max
                worst = name
            rms_acc += float(np.mean(err ** 2))
            count += 1
        rows.append({
            "len_hd": n_hue,
            "max_err": max_err,
            "worst": worst,
            "p95_err": float(np.percentile(np.concatenate(errors), 95)),
            "rms_err": float(np.sqrt(rms_acc / max(1, count))),
        })
    return rows


# ---------------------------------------------------------------------------
# Experiment 4: gain H-axis curvature distribution
# ---------------------------------------------------------------------------
def curvature_split(configs: dict) -> list:
    """Report the fine/coarse error contribution of each gain table."""
    rows = []
    for key, arr in configs.items():
        name = key.rsplit(":", 1)[-1]
        if "Gain" not in name:
            continue
        if "GainHby" in name:
            continue  # not used by the Lite path
        if float(arr.min()) < -10.0 or float(arr.max()) > 128.0:
            continue
        table = infer_gain_table(arr, 9 if name.endswith("byY") else 13)
        if float(np.abs(table - 127.0).max()) < 0.5:
            continue
        dense = _make_gain_table(curve2d_from_table(table), REF_LEN_AXIS, REF_LEN_HD)
        hue_g = idw_grid(REF_LEN_HD)
        curvature = np.abs(np.diff(dense, n=2, axis=1)).mean(axis=0)
        centers = hue_g[1:-1]
        fine_mask = centers < FINE_SPAN
        fine = float(curvature[fine_mask].sum())
        total = float(curvature.sum())
        rows.append({
            "table": key,
            "fine_share": fine / total if total > 0 else 0.0,
            "angle_share": FINE_SPAN / 360.0,
        })
    return rows


# ---------------------------------------------------------------------------
# Step 5.4: GainVbyS usage statistics
# ---------------------------------------------------------------------------
def gain_vby_s_stats(configs: dict) -> list:
    """Summarise how much ``GainVbyS`` deviates from neutral in configs."""
    rows = []
    for key, arr in configs.items():
        if not key.endswith("acmTableGainYbyS"):
            continue
        if arr.size < 100:
            continue
        dev = np.abs(arr - 127.0)
        rows.append({
            "config": key.split(":", 1)[0],
            "non_neutral": float(np.count_nonzero(dev > 0.5)) / arr.size,
            "max_dev": float(dev.max()),
            "range": (int(arr.min()), int(arr.max())),
        })
    return rows


# ---------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------
def _print_table(title: str, rows: list, columns: list) -> None:
    """Print a list of dicts as a compact markdown table."""
    print(f"\n### {title}")
    if not rows:
        print("(no data)")
        return
    header = "| " + " | ".join(columns) + " |"
    sep = "| " + " | ".join("---" for _ in columns) + " |"
    print(header)
    print(sep)
    for row in rows:
        cells = []
        for col in columns:
            val = row[col]
            if isinstance(val, float):
                cells.append(f"{val:.4f}" if abs(val) < 10 else f"{val:.2f}")
            else:
                cells.append(str(val))
        print("| " + " | ".join(cells) + " |")


def main() -> None:
    """Run the requested LUT-domain experiments."""
    parser = argparse.ArgumentParser(description="ACM_LITE LUT length sizing study")
    parser.add_argument("--quick", action="store_true",
                        help="only run the config statistics and curvature study")
    parser.add_argument("--all", action="store_true", help="run every experiment")
    parser.add_argument("--top", type=int, default=12,
                        help="number of rows to show in the delta length table")
    parser.add_argument("--extra-config", action="append", default=[],
                        help="extra ACM configuration json to include in the study")
    args = parser.parse_args()

    configs = collect_config_tables(extra_paths=args.extra_config)
    print(f"loaded {len(configs)} acm tables from data/*.json")

    vby_s = gain_vby_s_stats(configs)
    _print_table("5.4 GainVbyS usage", vby_s,
                 ["config", "non_neutral", "max_dev", "range"])

    split = curvature_split(configs)
    _print_table("4 gain H-axis curvature", split,
                 ["table", "fine_share", "angle_share"])

    if args.quick or not args.all:
        return

    delta_curves = build_delta_curves(configs)
    print(f"\ndelta curves: {len(delta_curves)}")
    rows = evaluate_delta_lengths(delta_curves)
    rows.sort(key=lambda r: (r["max_err"], r["bits"]))
    _print_table("1 delta len_h / fine ratio (sorted by max error)",
                 rows[:args.top],
                 ["len_h", "fine_ratio", "n_fine", "n_coarse",
                  "fine_step", "coarse_step", "max_err", "worst", "rms_err",
                  "step_err", "bits"])

    gain_curves = build_gain_curves(configs)
    print(f"\ngain curves: {len(gain_curves)}")
    axis_rows = evaluate_gain_axis_lengths(gain_curves)
    _print_table("2 gain len_y / len_s (len_hd = 17)", axis_rows,
                 ["len_axis", "len_hd", "max_err", "worst", "p95_err", "rms_err"])

    hue_rows = evaluate_gain_hue_lengths(gain_curves)
    _print_table("3 gain len_hd (len_y = 9, len_s = 8)", hue_rows,
                 ["len_hd", "max_err", "worst", "p95_err", "rms_err"])


if __name__ == "__main__":
    main()
