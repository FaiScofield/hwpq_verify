"""
GainVbyS ablation study for ACM_LITE.

Compares the Lite pipeline with three gain tables (VbyV, SbyY, SbyS) against
four gain tables (adding VbyS, i.e. luminance controlled by saturation).
DeltaY is taken from a configuration whose delta table is non-zero, otherwise
GainVbyS has no visible effect (delta V = 0).

Usage:
    py -3 script/tool/acm_lite_vbys_ablation.py ^
        --config "e:/.../pq_config.json" --delta-y-config data/tmp_acm_config.json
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

from acm_lite_e2e_check import (                          # noqa: E402
    INPUTS, apply_acm, build_acm, ciede2000, chromatic_mask,
    load_curves, load_yuv444, srgb_to_lab,
)


def main() -> None:
    """Run the 3-table vs 4-table comparison on the configured clips."""
    parser = argparse.ArgumentParser(description="ACM_LITE GainVbyS ablation")
    parser.add_argument("--config", required=True,
                        help="configuration providing the gain tables")
    parser.add_argument("--delta-y-config", default="data/tmp_acm_config.json",
                        help="configuration providing a non-zero DeltaY curve")
    parser.add_argument("--len-s", type=int, default=13, choices=(8, 13))
    parser.add_argument("--clip", default="",
                        help="only process clips whose file name contains this text")
    args = parser.parse_args()

    curves = load_curves(args.config)
    dy_curves = load_curves(os.path.join(_ROOT, args.delta_y_config)
                            if not os.path.isabs(args.delta_y_config) else args.delta_y_config)
    if "delta_ybyh" not in dy_curves["delta"]:
        raise SystemExit("delta-y-config does not provide DeltaYbyH")
    curves["delta"]["delta_ybyh"] = dy_curves["delta"]["delta_ybyh"]
    print(f"DeltaY source: {args.delta_y_config}")
    print(f"gain tables  : {sorted(curves['gain'])}")

    inputs = INPUTS
    if args.clip:
        inputs = [item for item in inputs if args.clip in os.path.basename(item[0])]

    print(f"{'clip':18s} {'mean':>7s} {'p95':>7s} {'max':>7s} {'>0.1':>7s} {'>0.5':>7s}")
    for path, width, height, fmt in inputs:
        if not os.path.isfile(path):
            print(f"{os.path.basename(path)} missing")
            continue
        frame = load_yuv444(path, width, height, fmt)
        mask = chromatic_mask(frame)

        acm3 = build_acm(curves, 12, 20, len_s=args.len_s)
        # Neutralising GainVbyS reproduces the three-table baseline.
        acm3.lut_gain_ybys[:] = 127
        acm4 = build_acm(curves, 12, 20, len_s=args.len_s)
        rgb3 = apply_acm(acm3, frame)
        rgb4 = apply_acm(acm4, frame)
        de = ciede2000(srgb_to_lab(rgb3), srgb_to_lab(rgb4))[mask]
        if de.size == 0:
            print(f"{os.path.basename(path)[:18]:18s} no chromatic pixels")
            continue
        print(f"{os.path.basename(path)[:18]:18s} {float(de.mean()):7.3f} "
              f"{float(np.percentile(de, 95)):7.3f} {float(de.max()):7.3f} "
              f"{float(np.mean(de > 0.1)):7.3f} {float(np.mean(de > 0.5)):7.3f}")

        gain_ys = acm4._last_gain_ys
        print(f"{'  GainVbyS':18s} min={float(gain_ys.min()):.3f} "
              f"max={float(gain_ys.max()):.3f} mean={float(gain_ys.mean()):.3f}")


if __name__ == "__main__":
    main()
