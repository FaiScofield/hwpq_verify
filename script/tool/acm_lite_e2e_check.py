"""
End-to-end check for ACM_LITE delta-table lengths.

Runs the real ACM_LITE pipeline on raw YUV images and compares candidate
``len_h`` settings against a high-density reference, reporting CIEDE2000
statistics on chromatic pixels.

The gain tables are shared by the reference and every candidate, so the
reported error only reflects the delta-table length.

Usage:
    py -3 script/tool/acm_lite_e2e_check.py --config "e:/.../pq_config.json"
"""

import argparse
import os
import sys

import numpy as np

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)
_TOOL = os.path.join(_ROOT, "script", "tool")
if _TOOL not in sys.path:
    sys.path.insert(0, _TOOL)

from script.acm.acm_impls import AcmImplHwRkLite          # noqa: E402
from script.img_io import ImageFrame, _PLANAR_YUV_8       # noqa: E402
from acm_lite_lut_sizing import (                         # noqa: E402
    curve_from_table, curve2d_from_table, hue_grid, idw_grid,
    infer_gain_table, load_config_tables,
)

# Input clips: (path, width, height, format code).
INPUTS = [
    (r"G:\Project\pq\inputs\woman_1920x1080_709l_nv12.yuv", 1920, 1080, 0x9),
    (r"G:\Project\pq\inputs\flower_1920x1080_709l_nv12.yuv", 1920, 1080, 0x9),
    (r"G:\Project\pq\inputs\512x428_test_image_many_pattern_nv24.yuv", 512, 428, 0x4),
]

# Reference densities for the delta H table.
REF_N_FINE, REF_N_COARSE = 60, 120

# Candidate delta H partitions: fine ratio 0.375.
LEN_H_CANDIDATES = [33, 37, 41, 49]


# ---------------------------------------------------------------------------
# CIEDE2000
# ---------------------------------------------------------------------------
def srgb_to_lab(rgb: np.ndarray) -> np.ndarray:
    """Convert linear-free sRGB in [0, 1] to CIELAB (D65)."""
    c = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
    m = np.array([
        [0.4124564, 0.3575761, 0.1804375],
        [0.2126729, 0.7151522, 0.0721750],
        [0.0193339, 0.1191920, 0.9503041],
    ], dtype=np.float32)
    xyz = c @ m.T / np.array([0.95047, 1.0, 1.08883], dtype=np.float32)
    d = 6.0 / 29.0
    f = np.where(xyz > d ** 3, np.cbrt(xyz), xyz / (3 * d * d) + 4.0 / 29.0)
    return np.stack([
        116.0 * f[..., 1] - 16.0,
        500.0 * (f[..., 0] - f[..., 1]),
        200.0 * (f[..., 1] - f[..., 2]),
    ], axis=-1).astype(np.float32)


def ciede2000(lab1: np.ndarray, lab2: np.ndarray) -> np.ndarray:
    """Vectorised CIEDE2000 colour difference."""
    l1, a1, b1 = lab1[..., 0], lab1[..., 1], lab1[..., 2]
    l2, a2, b2 = lab2[..., 0], lab2[..., 1], lab2[..., 2]
    c1 = np.hypot(a1, b1)
    c2 = np.hypot(a2, b2)
    c_bar = 0.5 * (c1 + c2)
    g = 0.5 * (1.0 - np.sqrt(c_bar ** 7 / (c_bar ** 7 + 25.0 ** 7)))
    a1p = (1.0 + g) * a1
    a2p = (1.0 + g) * a2
    c1p = np.hypot(a1p, b1)
    c2p = np.hypot(a2p, b2)
    h1p = np.degrees(np.arctan2(b1, a1p)) % 360.0
    h2p = np.degrees(np.arctan2(b2, a2p)) % 360.0
    dl = l2 - l1
    dc = c2p - c1p
    dh = h2p - h1p
    dh = np.where(dh > 180.0, dh - 360.0, dh)
    dh = np.where(dh < -180.0, dh + 360.0, dh)
    dhp = 2.0 * np.sqrt(c1p * c2p) * np.sin(np.radians(dh) / 2.0)
    l_bar = 0.5 * (l1 + l2)
    c_bar_p = 0.5 * (c1p + c2p)
    h_bar = 0.5 * (h1p + h2p)
    h_bar = np.where(np.abs(h1p - h2p) > 180.0, h_bar + 180.0, h_bar)
    t = (1.0 - 0.17 * np.cos(np.radians(h_bar - 30.0))
         + 0.24 * np.cos(np.radians(2.0 * h_bar))
         + 0.32 * np.cos(np.radians(3.0 * h_bar + 6.0))
         - 0.20 * np.cos(np.radians(4.0 * h_bar - 63.0)))
    sl = 1.0 + 0.015 * (l_bar - 50.0) ** 2 / np.sqrt(20.0 + (l_bar - 50.0) ** 2)
    sc = 1.0 + 0.045 * c_bar_p
    sh = 1.0 + 0.015 * c_bar_p * t
    rt = (-2.0 * np.sqrt(c_bar_p ** 7 / (c_bar_p ** 7 + 25.0 ** 7))
          * np.sin(np.radians(60.0 * np.exp(-((h_bar - 275.0) / 25.0) ** 2))))
    return np.sqrt((dl / sl) ** 2 + (dc / sc) ** 2 + (dhp / sh) ** 2
                   + rt * (dc / sc) * (dhp / sh))


# ---------------------------------------------------------------------------
# Table fitting
# ---------------------------------------------------------------------------
def fit_delta_table(fn, n_fine: int, n_coarse: int, lo: int, hi: int) -> np.ndarray:
    """Sample a continuous delta curve onto a Lite partition grid."""
    grid = hue_grid(n_fine, n_coarse)
    values = np.rint(fn(grid))
    return np.clip(values, lo, hi).astype(np.int16)


def fit_gain_table(fn, n_axis: int, n_hue: int) -> np.ndarray:
    """Sample a continuous gain function onto a ``[axis, hue]`` grid."""
    axis_g = np.linspace(0.0, 1.0, n_axis, dtype=np.float32)
    hue_g = idw_grid(n_hue)
    mesh_a, mesh_h = np.meshgrid(axis_g, hue_g, indexing="ij")
    return np.clip(np.rint(fn(mesh_a, mesh_h)), -128, 127).astype(np.int8)


def load_curves(path: str) -> dict:
    """Build the delta and gain curves from one configuration file."""
    tables = load_config_tables(path)
    delta_map = {
        "acmTableDeltaYbyH": "delta_ybyh",
        "acmTableDeltaSbyH": "delta_sbyh",
        "acmTableDeltaHbyH": "delta_hbyh",
    }
    delta = {}
    for key, arr in tables.items():
        name = key.rsplit("/", 1)[-1]
        if name in delta_map:
            delta[delta_map[name]] = curve_from_table(arr)
    gain = {}
    for key, arr in tables.items():
        name = key.rsplit("/", 1)[-1]
        if not name.startswith("acmTableGain") or "Hby" in name:
            continue
        if float(arr.min()) < -10.0 or float(arr.max()) > 128.0:
            continue
        axis_len = 9 if name.endswith("byY") else 13
        short = name.replace("acmTableGain", "").lower()
        gain[short] = curve2d_from_table(infer_gain_table(arr, axis_len))
    return {"delta": delta, "gain": gain}


def build_acm(curves: dict, n_fine: int, n_coarse: int,
              len_y: int = 9, len_s: int = 13, len_hd: int = 17) -> AcmImplHwRkLite:
    """Create a Lite instance filled from the fitted curves."""
    acm = AcmImplHwRkLite(len_y=len_y, len_s=len_s,
                          n_coarse=n_coarse, n_fine=n_fine, len_h2=len_hd)
    for name, fn in curves["delta"].items():
        attr = f"lut_{name}"
        if not hasattr(acm, attr):
            continue
        lut = getattr(acm, attr)
        lo = -64 if name.endswith("hbyh") else -255
        hi = 64 if name.endswith("hbyh") else 255
        getattr(acm, attr)[:] = fit_delta_table(fn, n_fine, n_coarse, lo, hi)
    for name, fn in curves["gain"].items():
        attr = f"lut_gain_{name}"
        if not hasattr(acm, attr):
            continue
        lut = getattr(acm, attr)
        getattr(acm, attr)[:] = fit_gain_table(fn, lut.shape[0], lut.shape[1])
    return acm


# ---------------------------------------------------------------------------
# Image helpers
# ---------------------------------------------------------------------------
def load_yuv444(path: str, width: int, height: int, fmt: int) -> ImageFrame:
    """Read one raw frame and normalise it to an 8-bit planar YUV444 frame."""
    frame = ImageFrame.from_file(path, width, height, fmt, clrspc=5)
    frame = frame.to_yuv444().demote_to_8bit()
    planar = frame.as_planar()
    return ImageFrame(planar[0], planar[1], planar[2], _PLANAR_YUV_8, frame.clrspc)


def frame_to_srgb(frame: ImageFrame) -> np.ndarray:
    """Convert a frame to sRGB floats in [0, 1] (input frame is preserved)."""
    rgb = frame.copy().to_rgb()
    planar = rgb.as_planar()
    return np.clip(planar.transpose(1, 2, 0).astype(np.float32) / 255.0, 0.0, 1.0)


def apply_acm(acm: AcmImplHwRkLite, frame: ImageFrame) -> np.ndarray:
    """Run the Lite pipeline and return sRGB floats."""
    planar = frame.as_planar()
    out = acm.do_acm_u8(planar, isRgb=False)
    out_frame = ImageFrame(out[0], out[1], out[2], frame.fmt, frame.clrspc)
    return frame_to_srgb(out_frame)


def chromatic_mask(frame: ImageFrame) -> np.ndarray:
    """Select pixels with enough chroma for a meaningful colour difference."""
    rgb = frame_to_srgb(frame)
    return rgb.max(axis=-1) - rgb.min(axis=-1) > 0.05


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
def main() -> None:
    """Run the delta-H length comparison on the configured clips."""
    parser = argparse.ArgumentParser(description="ACM_LITE end-to-end delta length check")
    parser.add_argument("--config", default=None,
                        help="ACM configuration json used to build the curves")
    parser.add_argument("--limit", type=int, default=0,
                        help="process at most N clips (0 = all)")
    parser.add_argument("--clip", default="",
                        help="only process clips whose file name contains this text")
    args = parser.parse_args()

    if not args.config or not os.path.isfile(args.config):
        raise SystemExit("--config must point to an ACM configuration json")

    curves = load_curves(args.config)
    print(f"delta curves: {sorted(curves['delta'])}, gain curves: {len(curves['gain'])}")

    inputs = INPUTS[:args.limit] if args.limit else INPUTS
    if args.clip:
        inputs = [item for item in inputs if args.clip in os.path.basename(item[0])]
    print(f"{'clip':16s} {'len_h':>5s} {'mean':>7s} {'p95':>7s} {'max':>7s} {'px':>9s}")
    for path, width, height, fmt in inputs:
        if not os.path.isfile(path):
            print(f"{os.path.basename(path)} missing")
            continue
        frame = load_yuv444(path, width, height, fmt)
        mask = chromatic_mask(frame)
        ref_acm = build_acm(curves, REF_N_FINE, REF_N_COARSE)
        ref_rgb = apply_acm(ref_acm, frame)
        ref_lab = srgb_to_lab(ref_rgb)
        for len_h in LEN_H_CANDIDATES:
            intervals = len_h - 1
            n_fine = int(round(intervals * 0.375))
            n_coarse = intervals - n_fine
            acm = build_acm(curves, n_fine, n_coarse)
            cand_rgb = apply_acm(acm, frame)
            de = ciede2000(ref_lab, srgb_to_lab(cand_rgb))[mask]
            if de.size == 0:
                continue
            print(f"{os.path.basename(path)[:16]:16s} {len_h:5d} "
                  f"{float(de.mean()):7.3f} {float(np.percentile(de, 95)):7.3f} "
                  f"{float(de.max()):7.3f} {de.size:9d}")


if __name__ == "__main__":
    main()
