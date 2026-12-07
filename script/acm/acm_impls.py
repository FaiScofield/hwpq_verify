"""
Copyright   : Copyright (c) 2026 by Rockchip. All right reserved.
FilePath    : acm_impls.py
Author      : vance.wu@rock-chips.com
Date        : 2026-06-14
Description : Concrete ACM implementation subclasses.

    * AcmImplHwRk       - hardware ACM, 4 LUTs at (9, 13, 65, 17)
    * AcmImplHwRkLite   - HW_VOP_CLUSTER (ACM_LITE HSV), fixed-point sync of
                          rkpq_acm_cluster.cpp, coarse/fine hue partition
                          (default 12+20 intervals)
    * AcmImplSwRk       - software ACM matching RK semantics, (9, 13, 65, 65)
    * AcmImplSwEvideo   - evideo ACM, (9, 13, 65, 65) with wider delta range
    * AcmImplSwVariant  - any (y, s, h, h2) with h2 <= h
LastEditTime: 2026-06-14
"""

import os
import sys
import json
import argparse
import numpy as np
from typing import Optional

if __package__:
    from .acm_impl_base import (
        AcmImplBase,
        ACM_DELTA_Y_MIN,
        ACM_DELTA_Y_MAX,
        ACM_DELTA_S_MIN,
        ACM_DELTA_S_MAX,
        ACM_DELTA_H_MIN,
        ACM_DELTA_H_MAX,
        ACM_LEN_H_MAX,
        ACM_LEN_H_MIN,
        ACM_HSV_GRAY_THRESHOLD_S,
        linear_resize_array_1d,
        linear_resize_array_2d,
        bicubic_resize_array_1d,
        bicubic_resize_array_2d,
    )
    from ..bcsh.hsv_adjust import rgb_to_hsv, hsv_to_rgb
    from ..csc.get_csc_coefs import g_y2r_mat_bt709, g_r2y_mat_bt709
    from . import cordic
    from .. import utils as utl
else:
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    from acm_impl_base import (
        AcmImplBase,
        ACM_DELTA_Y_MIN,
        ACM_DELTA_Y_MAX,
        ACM_DELTA_S_MIN,
        ACM_DELTA_S_MAX,
        ACM_DELTA_H_MIN,
        ACM_DELTA_H_MAX,
        ACM_LEN_H_MAX,
        ACM_LEN_H_MIN,
        ACM_HSV_GRAY_THRESHOLD_S,
        linear_resize_array_1d,
        linear_resize_array_2d,
        bicubic_resize_array_1d,
        bicubic_resize_array_2d,
    )
    from bcsh.hsv_adjust import rgb_to_hsv, hsv_to_rgb
    from csc.get_csc_coefs import g_y2r_mat_bt709, g_r2y_mat_bt709
    import cordic
    import utils as utl


# ---------------------------------------------------------------------------
# HW_VOP_CLUSTER fixed-point helpers (replicate rkpq_acm_cluster.cpp)
# ---------------------------------------------------------------------------
_CLUSTER_RCP_BITS = 21
_CLUSTER_RCP6_BITS = 24
_CLUSTER_RCP_MAX = 1023

_CLUSTER_TABLES: tuple | None = None


def _cluster_rcp_tables() -> tuple:
    """Build the reciprocal lookup tables of rkpq_acm_cluster.cpp (lazily).

    rcp[k]  = round(2^21 / k)    -- S = C/V, indexed by V (M)
    rcp6[k] = round(2^24 / (6k)) -- H = diff/(6C), indexed by C (chroma)
    """
    global _CLUSTER_TABLES
    if _CLUSTER_TABLES is None:
        k = np.arange(1, _CLUSTER_RCP_MAX + 1, dtype=np.int64)
        rcp = np.zeros(_CLUSTER_RCP_MAX + 1, dtype=np.int64)
        rcp[1:] = ((1 << _CLUSTER_RCP_BITS) + (k >> 1)) // k
        rcp6 = np.zeros(_CLUSTER_RCP_MAX + 1, dtype=np.int64)
        rcp6[1:] = ((1 << _CLUSTER_RCP6_BITS) + 3 * k) // (6 * k)
        _CLUSTER_TABLES = (rcp, rcp6)
    return _CLUSTER_TABLES


def _cluster_mul_q(a, b, rsh: int):
    """Signed fixed-point multiply with round: round(a*b / 2^rsh).

    Matches acm_mul_q() including the sign-aware rounding bias; numpy's
    arithmetic right shift on negatives replicates the C ``p >> 31`` term.
    """
    p = a * b
    return (p + (1 << (rsh - 1)) + (p >> 31)) >> rsh


def _cluster_div_2047_round(x):
    """Fast division by FIX_S_ONE(2047), matching div_2047_round()."""
    q = (x + 1024 + (x >> 31)) >> 11  # round(x/2048)
    r = (q + 1024 + (q >> 31)) >> 11  # round(q/2048)
    return q + r                      # ~ x/2047


def _cluster_sample_delta_lut(lut: np.ndarray, h_idx_q6_7):
    """1D delta LUT sampling with packed q6_7 index (sample_delta_lut())."""
    i0 = h_idx_q6_7 >> 7
    w1 = h_idx_q6_7 & 127
    w0 = 128 - w1
    i1 = np.minimum(i0 + 1, lut.size - 1)
    num = lut[i0] * w0 + lut[i1] * w1
    return (num + 64 + (num >> 15)) >> 7


def _cluster_sample_gain_lut2d(lut2d: np.ndarray, ys_idx_q3_7, hd_idx_q4_7):
    """2D gain LUT sampling, layout [axis][hue] (sample_gain_lut2d())."""
    h0 = hd_idx_q4_7 >> 7
    wh1 = hd_idx_q4_7 & 127
    wh0 = 128 - wh1
    h1 = np.minimum(h0 + 1, lut2d.shape[1] - 1)
    y0 = ys_idx_q3_7 >> 7
    wy1 = ys_idx_q3_7 & 127
    wy0 = 128 - wy1
    y1 = np.minimum(y0 + 1, lut2d.shape[0] - 1)
    top = lut2d[y0, h0] * wh0 + lut2d[y0, h1] * wh1
    bot = lut2d[y1, h0] * wh0 + lut2d[y1, h1] * wh1
    top = (top + 64 + (top >> 15)) >> 7
    bot = (bot + 64 + (bot >> 15)) >> 7
    out = top * wy0 + bot * wy1
    return (out + 64 + (out >> 15)) >> 7


# 13-bit CSC coefficient tables (acm_csc_y2r_table / acm_csc_r2y_table).
# Index [cs][limited]: cs 0=BT601, 1=BT709, 2=BT2020; limited: 0=full, 1=limited.
_CLUSTER_CSC_Y2R = (
    ((8192, 0, 11485, 8192, -2819, -5850, 8192, 14516, 0, -5880320, 4438528, -7432192),
     (9567, 0, 13113, 9567, -3219, -6679, 9567, 16574, 0, -7326144, 4455488, -9098176)),
    ((8192, 0, 12901, 8192, -1535, -3835, 8192, 15201, 0, -6605312, 2749440, -7782912),
     (9567, 0, 14729, 9567, -1752, -4378, 9567, 17356, 0, -8153536, 2526272, -9498560)),
    ((8192, 0, 12080, 8192, -1348, -4681, 8192, 15412, 0, -6184960, 3086848, -7890944),
     (9567, 0, 13792, 9567, -1539, -5344, 9567, 17597, 0, -7673792, 2911808, -9621952)),
)
_CLUSTER_CSC_R2Y = (
    ((2449, 4809, 934, -1382, -2714, 4096, 4096, -3430, -666, 0, 4194304, 4194304),
     (2097, 4118, 800, -1211, -2377, 3588, 3587, -3004, -583, 524288, 4194304, 4194304)),
    ((1742, 5859, 591, -939, -3157, 4096, 4096, -3720, -376, 0, 4194304, 4194304),
     (1491, 5017, 507, -822, -2765, 3587, 3588, -3259, -329, 524288, 4194304, 4194304)),
    ((2152, 5554, 486, -1144, -2952, 4096, 4096, -3767, -329, 0, 4194304, 4194304),
     (1843, 4756, 416, -1002, -2586, 3588, 3588, -3299, -289, 524288, 4194304, 4194304)),
)

# Hexagon segment channel roles: TAB[seg] = {M channel, m channel, changing
# channel} with channel indices 0/1/2 = R/G/B (hsv2rgb hexwalk).
_CLUSTER_HEX_TAB = (
    (0, 2, 1),
    (1, 2, 0),
    (1, 0, 2),
    (2, 0, 1),
    (2, 1, 0),
    (0, 1, 2),
)


# ---------------------------------------------------------------------------
# AcmImplHwRk
# ---------------------------------------------------------------------------
class AcmImplHwRk(AcmImplBase):
    """ACM implementation for RK VOP hardware. len_h2 = 17."""

    def __init__(
        self,
        len_y: int = 9,
        len_s: int = 13,
        len_h: int = 65,
        len_h2: int = 17,
        delta_range: tuple = (0.25, 0.25, 64),
        use_cordic: bool = True,
    ):
        super().__init__(
            len_y=len_y, len_s=len_s, len_h=len_h, len_hd=len_h2, delta_range=delta_range, use_cordic=use_cordic
        )
        self.name = "AcmImplHwRk"
        print("[ACM] created AcmImplHwRk.")

    ## override
    def do_acm_u8(self, planar_data: np.ndarray, isRgb: bool = False, use_cordic: Optional[bool] = None) -> np.ndarray:
        """Hardware ACM on 8-bit YUV444p — replicates rkvop_pq_acm::process2()."""
        if isRgb:
            return super().do_acm_u8(planar_data, isRgb=True)
        return self._do_acm_hw(planar_data, 8)

    def do_acm_u10(self, planar_data: np.ndarray, isRgb: bool = False, use_cordic: Optional[bool] = None) -> np.ndarray:
        """Hardware ACM on 10-bit YUV444p — replicates rkvop_pq_acm::process2()."""
        if isRgb:
            return super().do_acm_u10(planar_data, isRgb=True)
        return self._do_acm_hw(planar_data, 10)

    def _do_acm_hw(self, planar_data: np.ndarray, depth: int) -> np.ndarray:
        """Replicate rkvop_pq_acm::process2() fixed‑point ACM pipeline.

        Uses depth‑specific acm_fix_coef (8‑bit: dc_UV=128/Ymax=255/Smax=181;
        10‑bit: dc_UV=512/Ymax=1023/Smax=724).  No bit‑depth promotion is
        applied — values stay in their native range, matching the C++ behaviour.
        """

        # ---- C++ macro replicas ----
        def SHIFT_ROUND_S32(x, n):
            return np.right_shift(x + (1 << (n - 1)) + np.right_shift(x, 31), n)

        _, H_img, W_img = planar_data.shape
        is_u8 = depth == 8

        # ---- acm_fix_coef (acm_8bit / acm_10bit) ----
        dc_UV = 128 if is_u8 else 512
        YUV_maxvalue = 255 if is_u8 else 1023
        S_maxvalue = 181 if is_u8 else 724

        # ---- bit-width constants ----
        ACM_FIX_BIT_WEIGHT_Y = 7
        ACM_FIX_BIT_WEIGHT_S = 7
        ACM_FIX_BIT_WEIGHT_H = 7
        ACM_FIX_BIT_WEIGHT_HD = 7
        ACM_FIX_BIT_WEIGHT_KEEP = 2
        RKVOP_PQ_ACM_CORDIC_S_BITS = 3
        RKVOP_PQ_ACM_TANTABFIXTMP = 46080

        delta_lut = (
            self.lut_delta_ybyh.astype(np.int32),
            self.lut_delta_hbyh.astype(np.int32),
            self.lut_delta_sbyh.astype(np.int32),
        )
        # Keep gain LUTs in the unified (Y/S, HD) layout used by the sampler.
        gain_lut_hy = (
            self.lut_gain_ybyy.astype(np.int32),
            self.lut_gain_hbyy.astype(np.int32),
            self.lut_gain_sbyy.astype(np.int32),
        )
        gain_lut_hs = (
            self.lut_gain_ybys.astype(np.int32),
            self.lut_gain_hbys.astype(np.int32),
            self.lut_gain_sbys.astype(np.int32),
        )

        # ---- 1. Extract planar channels ----
        Y = planar_data[0].astype(np.int32)
        U = planar_data[1].astype(np.int32)
        V = planar_data[2].astype(np.int32)
        CB = U - dc_UV
        CR = V - dc_UV

        # ---- 2. CORDIC: CB/CR → H/S ----
        H, S, _, _ = cordic.cordic_cbcr2hs(CB, CR, depth, 13, 6, RKVOP_PQ_ACM_CORDIC_S_BITS)
        HP = np.right_shift(H + RKVOP_PQ_ACM_TANTABFIXTMP, 6)

        # ---- 3. H index / weight ----
        shiftH = 17 - 6 - ACM_FIX_BIT_WEIGHT_H
        if shiftH > 0:
            H_idx_wgt = np.right_shift(HP * 91 + (1 << (shiftH - 1)), shiftH)
        else:
            H_idx_wgt = HP * 91
        idxH0 = np.right_shift(H_idx_wgt, ACM_FIX_BIT_WEIGHT_H)
        idxH1 = np.minimum(idxH0 + 1, 64)
        wgtH1 = H_idx_wgt & ((1 << ACM_FIX_BIT_WEIGHT_H) - 1)
        wgtH0 = (1 << ACM_FIX_BIT_WEIGHT_H) - wgtH1

        # ---- 4. HD index / weight (len_hd=17) ----
        if self.len_hd == self.len_h:
            idxHD0, idxHD1 = idxH0, idxH1
            wgtHD1, wgtHD0 = wgtH1, wgtH0
        else:
            shiftHD = 17 - 4 - ACM_FIX_BIT_WEIGHT_HD
            if shiftHD > 0:
                HD_idx_wgt = np.right_shift(HP * 91 + (1 << (shiftHD - 1)), shiftHD)
            else:
                HD_idx_wgt = HP * 91
            idxHD0 = np.right_shift(HD_idx_wgt, ACM_FIX_BIT_WEIGHT_HD)
            idxHD1 = np.minimum(idxHD0 + 1, 16)
            wgtHD1 = HD_idx_wgt & ((1 << ACM_FIX_BIT_WEIGHT_HD) - 1)
            wgtHD0 = (1 << ACM_FIX_BIT_WEIGHT_HD) - wgtHD1

        # ---- 5. Y index / weight ----
        idxY0 = np.right_shift(Y, ACM_FIX_BIT_WEIGHT_Y)
        idxY1 = np.minimum(idxY0 + 1, 8)
        wgtY1 = np.bitwise_and(Y, (1 << ACM_FIX_BIT_WEIGHT_Y) - 1)
        wgtY0 = (1 << ACM_FIX_BIT_WEIGHT_Y) - wgtY1

        # ---- 6. S index / weight ----
        shiftS = 17 - 4 - ACM_FIX_BIT_WEIGHT_S
        if shiftS > 0:
            S_idx_wgt = np.right_shift(S * 17 + (1 << (shiftS - 1)), shiftS)
        else:
            S_idx_wgt = S * 17
        idxS0 = np.right_shift(S_idx_wgt, ACM_FIX_BIT_WEIGHT_S)
        idxS1 = np.minimum(idxS0 + 1, 12)
        wgtS1 = S_idx_wgt & ((1 << ACM_FIX_BIT_WEIGHT_S) - 1)
        wgtS0 = (1 << ACM_FIX_BIT_WEIGHT_S) - wgtS1

        # ---- 7. Pre-compute bilinear weights ----
        wgtFixBitYH = ACM_FIX_BIT_WEIGHT_Y + ACM_FIX_BIT_WEIGHT_HD
        wgtYH00 = wgtY0 * wgtHD0
        wgtYH01 = wgtY0 * wgtHD1
        wgtYH10 = wgtY1 * wgtHD0
        wgtYH11 = wgtY1 * wgtHD1

        wgtFixBitSH = ACM_FIX_BIT_WEIGHT_S + ACM_FIX_BIT_WEIGHT_HD
        wgtSH00 = wgtS0 * wgtHD0
        wgtSH01 = wgtS0 * wgtHD1
        wgtSH10 = wgtS1 * wgtHD0
        wgtSH11 = wgtS1 * wgtHD1

        # ---- helper: 4‑point bilinear lookup ----
        def _sample_4pt(lut, iH0, iH1, iV0, iV1, w00, w01, w10, w11, wgtFixBits):
            tl = lut[iV0, iH0] * w00
            tr = lut[iV0, iH1] * w01
            bl = lut[iV1, iH0] * w10
            br = lut[iV1, iH1] * w11
            return SHIFT_ROUND_S32(tl + tr + bl + br, wgtFixBits - ACM_FIX_BIT_WEIGHT_KEEP)

        # ---- 8. 1D delta lookup ----
        def _delta_1d(lut_1d, idx0, idx1, w0, w1):
            d0 = lut_1d[idx0] * w0
            d1 = lut_1d[idx1] * w1
            return SHIFT_ROUND_S32(d0 + d1, ACM_FIX_BIT_WEIGHT_H - ACM_FIX_BIT_WEIGHT_KEEP)

        dy = _delta_1d(delta_lut[0], idxH0, idxH1, wgtH0, wgtH1)
        dh = _delta_1d(delta_lut[1], idxH0, idxH1, wgtH0, wgtH1)
        ds = _delta_1d(delta_lut[2], idxH0, idxH1, wgtH0, wgtH1)

        # ---- 9. Apply global gain to delta ----
        dy = SHIFT_ROUND_S32(dy.astype(np.int64) * self.gain_y, 8).astype(np.int32)
        dh = SHIFT_ROUND_S32(dh.astype(np.int64) * self.gain_h, 8).astype(np.int32)
        ds = SHIFT_ROUND_S32(ds.astype(np.int64) * self.gain_s, 8).astype(np.int32)
        dy = np.clip(dy, -1023, 1023)
        dh = np.clip(dh, -255, 255)
        ds = np.clip(ds, -1023, 1023)

        # ---- 10. 2D gain lookups ----
        if self.ignore_gain_luts:
            wy_hy = np.full_like(dy, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
            wh_hy = np.full_like(dh, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
            ws_hy = np.full_like(ds, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
            wy_hs = np.full_like(dy, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
            wh_hs = np.full_like(dh, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
            ws_hs = np.full_like(ds, 128 << ACM_FIX_BIT_WEIGHT_KEEP, dtype=np.int32)
        else:
            wy_hy = _sample_4pt(
                gain_lut_hy[0], idxHD0, idxHD1, idxY0, idxY1, wgtYH00, wgtYH01, wgtYH10, wgtYH11, wgtFixBitYH
            )
            wh_hy = _sample_4pt(
                gain_lut_hy[1], idxHD0, idxHD1, idxY0, idxY1, wgtYH00, wgtYH01, wgtYH10, wgtYH11, wgtFixBitYH
            )
            ws_hy = _sample_4pt(
                gain_lut_hy[2], idxHD0, idxHD1, idxY0, idxY1, wgtYH00, wgtYH01, wgtYH10, wgtYH11, wgtFixBitYH
            )
            wy_hs = _sample_4pt(
                gain_lut_hs[0], idxHD0, idxHD1, idxS0, idxS1, wgtSH00, wgtSH01, wgtSH10, wgtSH11, wgtFixBitSH
            )
            wh_hs = _sample_4pt(
                gain_lut_hs[1], idxHD0, idxHD1, idxS0, idxS1, wgtSH00, wgtSH01, wgtSH10, wgtSH11, wgtFixBitSH
            )
            ws_hs = _sample_4pt(
                gain_lut_hs[2], idxHD0, idxHD1, idxS0, idxS1, wgtSH00, wgtSH01, wgtSH10, wgtSH11, wgtFixBitSH
            )

        # ---- 10b. Save raw intermediate values for UI inspection ----
        # Normalise HW fixed-point values to match _do_acm_yuv semantics.
        # delta_y/s: HW range [-1023,1023] -> normalised [-0.25, 0.25]
        # delta_h:   HW range [-255, 255]  -> normalised [-64, 64]
        # gain_*:    HW range (unity=512)  -> normalised [-1, 1]
        self._last_delta_y_raw = dy.astype(np.float32) / 4095.0
        self._last_delta_s_raw = ds.astype(np.float32) / 4095.0
        self._last_delta_h_raw = dh.astype(np.float32) / 4.0
        self._last_gain_yy = wy_hy.astype(np.float32) / 511.0
        self._last_gain_ys = wy_hs.astype(np.float32) / 511.0
        self._last_gain_sy = ws_hy.astype(np.float32) / 511.0
        self._last_gain_ss = ws_hs.astype(np.float32) / 511.0
        self._last_gain_hy = wh_hy.astype(np.float32) / 511.0
        self._last_gain_hs = wh_hs.astype(np.float32) / 511.0
        self._last_intermediate_shape = dy.shape
        # ---- 11. Dual-gain delta chain ----
        Ydel0 = dy * wy_hy # S9*S8.2
        Hdel0 = dh * wh_hy
        Sdel0 = ds * ws_hy
        Ydel1 = SHIFT_ROUND_S32(Ydel0, 9) # S8.2
        Hdel1 = SHIFT_ROUND_S32(Hdel0, 9)
        Sdel1 = SHIFT_ROUND_S32(Sdel0, 9)

        Ydel2 = Ydel1 * wy_hs #S8.2*S8.2
        Hdel2 = Hdel1 * wh_hs
        Sdel2 = Sdel1 * ws_hs
        Ydel3 = SHIFT_ROUND_S32(Ydel2, 11) # S9
        Hdel3 = SHIFT_ROUND_S32(Hdel2, 3)
        Sdel3 = SHIFT_ROUND_S32(Sdel2, 11 - RKVOP_PQ_ACM_CORDIC_S_BITS) # S9.3

        # ---- 12. Zero delta when S == 0 ----
        # 1/4 scale for 8-bit (10-bit delta domain)
        Ydel = SHIFT_ROUND_S32(Ydel3, 2) if is_u8 else Ydel3
        Sdel = SHIFT_ROUND_S32(Sdel3, 2) if is_u8 else Sdel3
        Sdel = np.where(S == 0, 0, Sdel)
        Hdel = np.where(S == 0, 0, Hdel3)

        # ---- 13. Apply result to Y / S / H ----
        YO = np.clip(Y + Ydel, 0, YUV_maxvalue)
        SO = np.clip(S + Sdel, 0, S_maxvalue << RKVOP_PQ_ACM_CORDIC_S_BITS)

        HO = H + Hdel
        pi_flag = (HO < -RKVOP_PQ_ACM_TANTABFIXTMP).astype(np.int32) - (HO > RKVOP_PQ_ACM_TANTABFIXTMP).astype(np.int32)
        HO = HO + pi_flag * (2 * RKVOP_PQ_ACM_TANTABFIXTMP)

        # ---- 14. CORDIC: H/S → CB/CR → U/V ----
        CB, CR = cordic.cordic_hs2cbcr(
            HO, SO, 16, depth + RKVOP_PQ_ACM_CORDIC_S_BITS, depth, 13, 6 - RKVOP_PQ_ACM_CORDIC_S_BITS
        )
        UO = np.clip(CB + dc_UV, 0, YUV_maxvalue)
        VO = np.clip(CR + dc_UV, 0, YUV_maxvalue)

        # ---- 15. Pack planar output ----
        out = np.empty((3, H_img, W_img), dtype=np.uint8 if is_u8 else np.uint16)
        out[0] = YO.astype(out.dtype)
        out[1] = UO.astype(out.dtype)
        out[2] = VO.astype(out.dtype)
        return out


# ---------------------------------------------------------------------------
# AcmImplHwRkLite
# ---------------------------------------------------------------------------
class AcmImplHwRkLite(AcmImplBase):
    """RK HW_VOP_CLUSTER (ACM_LITE HSV) color adjustment.

    Fixed-point replication of ``rkpq_acm_cluster.cpp`` (RK VOP cluster ACM).
    Processing domain is RGB/HSV: YUV input is converted to RGB through the
    13-bit fixed CSC tables first, then to HSV for H/V/S adjustment, and
    converted back at the end. The 1D delta LUTs (dY/dH/dS by H) use a
    two-segment hue partition:

      * fine segment   [0, 60]  with ``n_fine`` intervals (default 12, 5 deg)
      * coarse segment (60, 360) with ``n_coarse`` intervals (default 20, 15 deg)

    The table is point based: index 0 is 0 deg and the last point duplicates
    360 deg (= 0 deg), so hardware can interpolate the closing segment
    without address wrapping. ``len_h = n_fine + n_coarse + 1``.

    The 2D gain LUTs keep the legacy 17-point hue axis (``len_hd``) and are
    sampled uniformly starting from 0 deg. ``GainY_byY``, ``GainS_byY``,
    ``GainS_byS`` and ``GainY_byS`` are all sampled; ``GainH_byY`` and
    ``GainH_byS`` are ignored (their tables stay at the identity value for
    config compatibility).

    Fixed-point conventions (rkpq_acm_cluster.h):
      * delta tables are S8: 1 raw = 1/1023 (Y), 0.5 deg (H), 1/127 (S gain)
      * gain tables are S8:  ``gain = raw / 127`` (raw 127 = 1.0x)
      * global gains are Q8: register range [0, 1023] with 256 = 1.0x
      * S is Q11 with 1.0 = 2047 (FIX_S_ONE), hue is Q14 (360 deg = 16384)
      * chroma protect is a hard threshold on C = max-min (Q10, default 20)
    """

    HUE_START_DEG = 0.0
    HUE_FINE_SPAN_DEG = 60.0
    HUE_COARSE_SPAN_DEG = 300.0

    # Fixed-point conventions of rkpq_acm_cluster.cpp
    FIX_BITS_H = 14
    FIX_H_ONE = 1 << FIX_BITS_H           # 16384 == 360 deg
    FIX_H_60_DEG = FIX_H_ONE // 6         # 2730, fine/coarse boundary
    FIX_BITS_S = 11
    FIX_S_ONE = (1 << FIX_BITS_S) - 1     # 2047, S normalized full scale
    PIX_ONE = 1023                        # fixed 10-bit pixel peak
    GAIN_ONE = 256                        # global gain neutral (Q8)

    # S8 raw delta clamp (rkpq_acm_cluster uses S8 tables for all deltas).
    DELTA_Y_CLAMP = (-127, 127)
    DELTA_S_CLAMP = (-127, 127)
    DELTA_H_CLAMP = (-127, 127)

    # Raw full-scale code ranges of the cluster delta tables. The normalisation
    # denominator is ``RAW_RANGE / delta_range``, so one raw code maps to
    # ``delta_range / RAW_RANGE`` in physical units. With the default
    # delta_range this yields 0.5 deg per raw for H, 1/1023 for Y and 1/127
    # for the multiplicative S gain.
    DELTA_H_RAW_RANGE = 127.0
    DELTA_Y_RAW_RANGE = 127.0
    DELTA_S_RAW_RANGE = 127.0

    # 2D gain table names kept by the base class; the Lite path samples the
    # first four and leaves the deleted ones untouched.
    LITE_GAIN_LUTS = ("gain_ybyy", "gain_sbyy", "gain_sbys", "gain_ybys")
    REMOVED_GAIN_LUTS = ("gain_hbyy", "gain_hbys")

    def __init__(
        self,
        len_y: int = 9,
        len_s: int = 8,
        n_coarse: int = 20,
        n_fine: int = 12,
        len_h2: int = 17,
        delta_range: tuple = (0.1241, 1.0, 63.5),
        use_cordic: bool = True,
        limited_range: bool = False,
        chroma_protect: float = ACM_HSV_GRAY_THRESHOLD_S,
    ):
        n_coarse = int(n_coarse)
        n_fine = int(n_fine)
        # Point-based table: the last point duplicates 360 deg (0 deg).
        len_h = n_coarse + n_fine + 1
        if n_coarse < 1 or n_fine < 1:
            raise ValueError(f"n_coarse/n_fine must be >= 1, got ({n_coarse}, {n_fine})")
        if not (ACM_LEN_H_MIN <= len_h <= ACM_LEN_H_MAX):
            raise ValueError(f"n_coarse + n_fine + 1 must be in [{ACM_LEN_H_MIN}, {ACM_LEN_H_MAX}], got {len_h}")
        if int(len_h2) > 0 and len_h < int(len_h2):
            raise ValueError(f"len_h ({len_h}) must be >= len_hd ({len_h2})")

        super().__init__(
            len_y=len_y,
            len_s=len_s,
            len_h=len_h,
            len_hd=len_h2,
            delta_range=delta_range,
            use_cordic=use_cordic,
        )
        self.name = "AcmImplHwRkLite"
        self.n_coarse = n_coarse
        self.n_fine = n_fine
        self.is_lut4rgb = True
        self.limited_range = bool(limited_range)
        self.chroma_protect = float(np.clip(chroma_protect, 0.0, 1.0))
        self._init_lite_gain_luts()
        print(
            f"[ACM] created AcmImplHwRkLite: fine={n_fine}, coarse={n_coarse}, "
            f"len_h={len_h}, gain hue axis={self.len_hd}, clip type={self.clip_type}"
        )

    # ------------------------------------------------------------------
    # Lite configuration helpers
    # ------------------------------------------------------------------
    def _init_lite_gain_luts(self) -> None:
        """Reset Lite gain LUTs to the identity gain value.

        Lite uses the same ``gain = raw / 127`` convention as the legacy
        paths, so 127 means 1.0x. The tables are set explicitly here to keep
        the Lite identity independent of the base-class defaults.
        """
        for name in self.LITE_GAIN_LUTS + self.REMOVED_GAIN_LUTS:
            for attr in (f"lut_{name}", f"_default_lut_{name}"):
                if hasattr(self, attr):
                    getattr(self, attr)[...] = 127

    def set_hue_partition(self, n_coarse: int, n_fine: int, kernel: np.ndarray = None) -> None:
        """Change the coarse/fine hue partition with hue-aware resampling.

        ``n_coarse`` / ``n_fine`` count intervals over [60, 360) and [0, 60)
        respectively. The table is point based, so ``len_h = n_coarse +
        n_fine + 1`` and the last point duplicates 360 deg. The current 1D
        delta LUTs are resampled by hue angle (not by array index) so that
        switching between partitions preserves the tuning curve. The resampled
        tables also become the new default set, so later ``set_len`` calls use
        the new partition as the canonical reference.
        """
        n_coarse = int(n_coarse)
        n_fine = int(n_fine)
        if n_coarse < 1 or n_fine < 1:
            raise ValueError(f"n_coarse/n_fine must be >= 1, got ({n_coarse}, {n_fine})")
        total = n_coarse + n_fine + 1
        if not (ACM_LEN_H_MIN <= total <= ACM_LEN_H_MAX):
            raise ValueError(f"n_coarse + n_fine + 1 must be in [{ACM_LEN_H_MIN}, {ACM_LEN_H_MAX}], got {total}")
        if total < self.len_hd:
            raise ValueError(f"len_h ({total}) must be >= len_hd ({self.len_hd})")

        old_n_coarse, old_n_fine = self.n_coarse, self.n_fine
        old_luts = (
            self.lut_delta_ybyh.copy(),
            self.lut_delta_sbyh.copy(),
            self.lut_delta_hbyh.copy(),
        )

        self.n_coarse = n_coarse
        self.n_fine = n_fine
        self.set_len(self.len_y, self.len_s, total, self.len_hd, kernel)

        old_total = old_n_coarse + old_n_fine + 1
        if len(old_luts[0]) != old_total:
            print(
                f"[ACM] hue partition resample skipped: current len_h({len(old_luts[0])}) "
                f"!= old partition({old_total})"
            )
            return

        old_angles = self._hue_grid(old_n_coarse, old_n_fine)
        new_angles = self._hue_grid(n_coarse, n_fine)
        new_y = self._circular_resample(old_angles, new_angles, old_luts[0])
        new_s = self._circular_resample(old_angles, new_angles, old_luts[1])
        new_h = self._circular_resample(old_angles, new_angles, old_luts[2])

        self._default_lut_delta_ybyh = np.clip(
            np.rint(new_y), self.DELTA_Y_CLAMP[0], self.DELTA_Y_CLAMP[1]
        ).astype(np.int16)
        self._default_lut_delta_sbyh = np.clip(
            np.rint(new_s), self.DELTA_S_CLAMP[0], self.DELTA_S_CLAMP[1]
        ).astype(np.int16)
        self._default_lut_delta_hbyh = np.clip(
            np.rint(new_h), self.DELTA_H_CLAMP[0], self.DELTA_H_CLAMP[1]
        ).astype(np.int16)
        self._default_len_h = total
        self.lut_delta_ybyh = self._default_lut_delta_ybyh.copy()
        self.lut_delta_sbyh = self._default_lut_delta_sbyh.copy()
        self.lut_delta_hbyh = self._default_lut_delta_hbyh.copy()
        self._sync_hue_closure()
        print(f"[ACM] hue partition changed to fine={n_fine}, coarse={n_coarse} (len_h={total})")

    def _sync_hue_closure(self) -> None:
        """Force the last hue-table point to equal index 0 (closed table).

        The 1D tables are point based with the final point at 360 deg, so the
        closing point must mirror index 0 for hardware interpolation. Both the
        running and the default tables are kept closed.
        """
        for name in ("delta_ybyh", "delta_sbyh", "delta_hbyh"):
            lut = getattr(self, f"lut_{name}", None)
            if lut is not None and lut.size > 1:
                lut[-1] = lut[0]
            default = getattr(self, f"_default_lut_{name}", None)
            if default is not None and default.size > 1:
                default[-1] = default[0]

    def _sync_hue_partition_from_len(self) -> None:
        """Keep n_coarse/n_fine consistent when len_h changes externally."""
        total = int(self.len_h)
        if getattr(self, "n_coarse", 0) + getattr(self, "n_fine", 0) + 1 == total:
            return
        intervals = max(2, total - 1)
        # Keep the documented fine-segment share (12 / 32 ~= 0.375).
        self.n_fine = max(1, int(round(intervals * 0.375)))
        self.n_coarse = intervals - self.n_fine
        print(f"[ACM] hue partition re-split to fine={self.n_fine}, coarse={self.n_coarse}")

    def _promote_current_to_default(self) -> None:
        """Promote the current tables/lengths to the canonical default set."""
        self._default_len_y = self.len_y
        self._default_len_s = self.len_s
        self._default_len_h = self.len_h
        self._default_len_hd = self.len_hd
        self._default_lut_delta_ybyh = self.lut_delta_ybyh.copy()
        self._default_lut_delta_sbyh = self.lut_delta_sbyh.copy()
        self._default_lut_delta_hbyh = self.lut_delta_hbyh.copy()
        for name in self.LITE_GAIN_LUTS + self.REMOVED_GAIN_LUTS:
            setattr(self, f"_default_lut_{name}", getattr(self, f"lut_{name}").copy())

    def set_len(self, len_y: int, len_s: int, len_h: int, len_hd: int = 0, kernel: np.ndarray = None) -> None:
        """Set LUT lengths; len_h is re-split when the partition changes."""
        if int(len_hd) > 0 and int(len_h) < int(len_hd):
            raise ValueError(f"len_h ({len_h}) must be >= len_hd ({len_hd})")
        super().set_len(len_y, len_s, len_h, len_hd, kernel)
        self._sync_hue_partition_from_len()
        self._promote_current_to_default()
        self._sync_hue_closure()

    def set_step(
        self, step_y: float, step_s: float, step_h: float, step_h2: float = 0.0, kernel: np.ndarray = None
    ) -> None:
        """Set LUT steps; keep the coarse/fine partition consistent."""
        super().set_step(step_y, step_s, step_h, step_h2, kernel)
        self._sync_hue_partition_from_len()
        self._promote_current_to_default()
        self._sync_hue_closure()

    def set_global_gains(self, gain_y: int, gain_s: int, gain_h: int) -> None:
        """Set global gains in [0, 1023] (256 = 1.0x, 1023 ~= 4.0x)."""
        super().set_global_gains(
            int(np.clip(gain_y, 0, 1023)),
            int(np.clip(gain_s, 0, 1023)),
            int(np.clip(gain_h, 0, 1023)),
        )

    def set_limited_range(self, limited: bool) -> None:
        """Select limited-range (True) or full-range (False) YUV I/O."""
        self.limited_range = bool(limited)
        print(f"[ACM] set limited range: {self.limited_range}")

    # ------------------------------------------------------------------
    # Config persistence
    # ------------------------------------------------------------------
    def dump_json(self, filename: str = "") -> bool:
        """Write the Lite config including the hue partition and HSV options."""
        if not filename:
            super().dump_json("")
            return True
        ok = super().dump_json(filename)
        if not ok:
            return False
        try:
            with open(filename, "r") as f:
                data = json.load(f)
            acm = data.get("pq_tuning_param", {}).get("acm", data)
            acm["acmLite"] = 1
            acm["acmHuePartitionCoarse"] = int(self.n_coarse)
            acm["acmHuePartitionFine"] = int(self.n_fine)
            acm["acmLimitedRange"] = int(bool(self.limited_range))
            acm["acmChromaProtect"] = float(self.chroma_protect)
            with open(filename, "w") as f:
                json.dump(data, f, indent=4, ensure_ascii=False, cls=utl.CompactArrayEncoder)
            return True
        except Exception as exc:
            print(f"[ACM] dump Lite config failed: {exc}")
            return False

    def load_json(self, filename: str) -> bool:
        """Load a config and restore the Lite hue partition and HSV options."""
        if not os.path.exists(filename) or not filename.endswith(".json"):
            return super().load_json(filename)

        try:
            with open(filename, "r") as f:
                raw = json.load(f)
            acm_data = raw.get("pq_tuning_param", {}).get("acm", raw.get("acm", raw))
        except Exception:
            return super().load_json(filename)

        is_lite = bool(acm_data.get("acmLite", 0))
        total = max(
            ACM_LEN_H_MIN,
            min(ACM_LEN_H_MAX, int(acm_data.get("lutLengthH", self.n_coarse + self.n_fine + 1))),
        )
        n_coarse = self.n_coarse
        n_fine = self.n_fine
        if is_lite:
            n_coarse = int(acm_data.get("acmHuePartitionCoarse", -1))
            n_fine = int(acm_data.get("acmHuePartitionFine", -1))
            if n_coarse < 1 or n_fine < 1 or n_coarse + n_fine + 1 != total:
                # Missing or legacy partition: fall back to the default ratio.
                intervals = max(2, total - 1)
                n_fine = max(1, int(round(intervals * 0.375)))
                n_coarse = intervals - n_fine
            # Align canonical lengths with the file so the base loader does
            # not resample the 1D delta LUTs by array index.
            self.n_coarse, self.n_fine = n_coarse, n_fine
            self._default_len_h = total
            self._default_len_y = int(acm_data.get("lutLengthY", self._default_len_y))
            self._default_len_s = int(acm_data.get("lutLengthS", self._default_len_s))
            self._default_len_hd = min(int(acm_data.get("lutLengthHD", self._default_len_hd)), total)
            self.len_y = self._default_len_y
            self.len_s = self._default_len_s
            self.len_h = total
            self.len_hd = self._default_len_hd

        ok = super().load_json(filename)
        if not ok:
            return False

        if is_lite:
            self.limited_range = bool(acm_data.get("acmLimitedRange", 0))
            self.chroma_protect = float(
                np.clip(acm_data.get("acmChromaProtect", self.chroma_protect), 0.0, 1.0)
            )
            self.n_coarse, self.n_fine = n_coarse, n_fine
            self._default_len_h = total
        else:
            # Legacy config: keep the Lite table closed with the default split.
            total = int(self.len_h)
            intervals = max(2, total - 1)
            self.n_fine = max(1, int(round(intervals * 0.375)))
            self.n_coarse = intervals - self.n_fine
            self._default_len_h = total

        self._sync_hue_closure()

        # Removed gain tables are not used by the Lite path; keep them at the
        # identity gain so the UI shows neutral data.
        for name in self.REMOVED_GAIN_LUTS:
            for attr in (f"lut_{name}", f"_default_lut_{name}"):
                if hasattr(self, attr):
                    getattr(self, attr)[...] = 127
        self.b_lut_ready = True
        print(f"[ACM] loaded Lite config: fine={self.n_fine}, coarse={self.n_coarse}, len_h={self.len_h}")
        return True

    # ------------------------------------------------------------------
    # Public processing entry
    # ------------------------------------------------------------------
    def do_acm_u8(self, planar_data: np.ndarray, isRgb: bool = False, use_cordic: Optional[bool] = None) -> np.ndarray:
        """Apply HW_VOP_CLUSTER to an 8-bit RGB or YUV444 planar image.

        The C model is fixed 10-bit, so 8-bit planes are bit-replicated into
        the 10-bit domain before processing and rounded back afterwards — the
        same conversion the verification exe performs on 8-bit inputs.
        """
        del use_cordic
        if isRgb:
            return self._do_acm_rgb_lite(planar_data)
        return self._do_acm_yuv_lite(planar_data, depth=8)

    def do_acm_u10(self, planar_data: np.ndarray, isRgb: bool = False, use_cordic: Optional[bool] = None) -> np.ndarray:
        """Apply HW_VOP_CLUSTER to a 10-bit RGB or YUV444 planar image."""
        del use_cordic
        if isRgb:
            return self._do_acm_rgb_lite(planar_data)
        return self._do_acm_yuv_lite(planar_data, depth=10)

    # ------------------------------------------------------------------
    # Bit-depth / domain conversion (the C model is fixed 10-bit)
    # ------------------------------------------------------------------
    @staticmethod
    def _to_10bit(plane: np.ndarray) -> np.ndarray:
        """Expand a pixel plane into the fixed 10-bit domain (u8: bit replication)."""
        x = plane.astype(np.int64)
        if plane.dtype == np.uint8:
            return (x << 2) | (x >> 6)  # 8 -> 10 bit replication, 255 -> 1023
        return x

    @staticmethod
    def _from_10bit_planes(planes, depth: int, dtype) -> np.ndarray:
        """Round fixed 10-bit planes back to the target bit depth ([3, H, W])."""
        out = np.empty((3,) + planes[0].shape, dtype=dtype)
        for i, x in enumerate(planes):
            if depth == 8:
                out[i] = np.clip((x + 2) >> 2, 0, 255)
            else:
                out[i] = np.clip(x, 0, 1023)
        return out

    @staticmethod
    def _csc_yuv_to_rgb(y, u, v, limited: bool, cs: int = 1):
        """13-bit fixed-point YUV444 -> RGB (acm_csc_y2r_table, no normalization)."""
        c = _CLUSTER_CSC_Y2R[cs][1 if limited else 0]

        def _conv(c0, c1, c2, off):
            acc = c0 * y + c1 * u + c2 * v + off
            acc = (acc + (1 << 12) + (acc >> 31)) >> 13
            return np.clip(acc, 0, 1023)

        return (
            _conv(c[0], c[1], c[2], c[9]),
            _conv(c[3], c[4], c[5], c[10]),
            _conv(c[6], c[7], c[8], c[11]),
        )

    @staticmethod
    def _csc_rgb_to_yuv(r, g, b, limited: bool, cs: int = 1):
        """13-bit fixed-point RGB -> YUV444 (acm_csc_r2y_table, no normalization)."""
        c = _CLUSTER_CSC_R2Y[cs][1 if limited else 0]

        def _conv(c0, c1, c2, off):
            acc = c0 * r + c1 * g + c2 * b + off
            acc = (acc + (1 << 12) + (acc >> 31)) >> 13
            return np.clip(acc, 0, 1023)

        return (
            _conv(c[0], c[1], c[2], c[9]),
            _conv(c[3], c[4], c[5], c[10]),
            _conv(c[6], c[7], c[8], c[11]),
        )

    def _do_acm_rgb_lite(self, planar_data: np.ndarray) -> np.ndarray:
        """Apply the fixed-point cluster chain to a full-range [H, W, 3] RGB image."""
        if planar_data.ndim != 3 or planar_data.shape[2] != 3:
            raise ValueError(f"RGB input must be [H, W, 3], got {planar_data.shape}")
        depth = 8 if planar_data.dtype == np.uint8 else 10
        r = self._to_10bit(planar_data[..., 0])
        g = self._to_10bit(planar_data[..., 1])
        b = self._to_10bit(planar_data[..., 2])
        r2, g2, b2 = self._proc_cluster_planes(r, g, b)
        return self._from_10bit_planes((r2, g2, b2), depth, np.uint8 if depth == 8 else np.uint16)

    def _do_acm_yuv_lite(self, planar_data: np.ndarray, depth: int) -> np.ndarray:
        """Apply the fixed-point cluster chain to a YUV444 planar image."""
        if planar_data.ndim != 3 or planar_data.shape[0] != 3:
            raise ValueError(f"YUV input must be [3, H, W], got {planar_data.shape}")
        y = self._to_10bit(planar_data[0])
        u = self._to_10bit(planar_data[1])
        v = self._to_10bit(planar_data[2])
        r, g, b = self._csc_yuv_to_rgb(y, u, v, self.limited_range)
        r2, g2, b2 = self._proc_cluster_planes(r, g, b)
        y2, u2, v2 = self._csc_rgb_to_yuv(r2, g2, b2, self.limited_range)
        return self._from_10bit_planes((y2, u2, v2), depth, np.uint8 if depth == 8 else np.uint16)

    def apply_hue_preserve(self, rgb: np.ndarray) -> np.ndarray:
        """YUV->RGB gamut mapping: plain per-channel clip (C model behavior).

        ``rkpq_acm_cluster::yuv444_to_rgb()`` simply clips to [0, 1023]; the
        hue-preserve clip strategies of the float reference are not used.
        """
        return np.clip(rgb, 0.0, 1.0)

    # ------------------------------------------------------------------
    # Fixed-point HSV core (replicates rkvop_pq_acm_cluster)
    # ------------------------------------------------------------------
    @classmethod
    def _rgb2hsv_fix(cls, r, g, b):
        """Fixed-point rgb2hsv with rcp/rcp6 tables (replicates rgb2hsv()).

        Input planes are the fixed 10-bit domain; returns (h14 Q14, s11 Q11,
        v10 pixel domain, c10 chroma).
        """
        rcp, rcp6 = _cluster_rcp_tables()
        M = np.maximum(np.maximum(r, g), b)
        m = np.minimum(np.minimum(r, g), b)
        C = M - m
        s_q11 = _cluster_mul_q(C, rcp[M], _CLUSTER_RCP_BITS - cls.FIX_BITS_S)
        s11 = np.clip(s_q11, 0, cls.FIX_S_ONE)
        h14 = np.zeros_like(C)
        nz = C > 0
        if np.any(nz):
            r6 = rcp6[C[nz]]
            sh = _CLUSTER_RCP6_BITS - cls.FIX_BITS_H
            hR = (_cluster_mul_q(g[nz] - b[nz], r6, sh) + cls.FIX_H_ONE) & (cls.FIX_H_ONE - 1)
            hG = _cluster_mul_q(b[nz] - r[nz], r6, sh) + 5461
            hB = _cluster_mul_q(r[nz] - g[nz], r6, sh) + 10923
            Mn = M[nz]
            mR = Mn == r[nz]
            mG = (Mn == g[nz]) & ~mR
            mB = (Mn == b[nz]) & ~(mR | mG)
            h14[nz] = np.where(mR, hR, np.where(mG, hG, hB))
        return h14, s11, M, C

    @classmethod
    def _hsv2rgb_fix(cls, h14, s11, v):
        """Fixed-point hsv2rgb hexagon walk (replicates hsv2rgb()).

        C is reconstructed with div_2047_round, then the segment TAB maps
        M/m/mid onto R/G/B; gray pixels (S==0) pass V through unchanged.
        """
        gray = s11 == 0
        C = _cluster_div_2047_round(s11 * v)
        m = v - C
        t = h14 * 6
        seg = np.clip(t >> cls.FIX_BITS_H, 0, 5)
        f14 = t & (cls.FIX_H_ONE - 1)
        dm = (C * f14 + (1 << (cls.FIX_BITS_H - 1))) >> cls.FIX_BITS_H
        mid = np.where((seg & 1) == 1, v - dm, m + dm)
        tab = np.array(_CLUSTER_HEX_TAB)
        # TAB[seg] = {M channel, m channel, changing channel} as CHANNEL indices
        mch = tab[seg, 0]  # channel index that receives M
        dch = tab[seg, 2]  # channel index that receives mid (the rest get m)
        ch = np.empty((3,) + v.shape, dtype=np.int64)
        for c in range(3):
            ch[c] = np.where(mch == c, v, np.where(dch == c, mid, m))
        return np.where(gray, v, np.clip(ch, 0, cls.PIX_ONE))

    def _hue_index_q6_7(self, h14):
        """Hue position for the 1D delta LUTs, packed q6_7 (idx<<7 | weight).

        The fine segment [0, 60 deg] holds ``n_fine`` intervals and the coarse
        segment (60, 360) holds ``n_coarse`` intervals. With the default
        12/20 split the arithmetic is bit-exact with proc_pixel(); other
        splits use the same rational layout.
        """
        n_fine, n_coarse = self.n_fine, self.n_coarse
        is_fine = h14 <= self.FIX_H_60_DEG
        q_fine = (h14 * 6 * n_fine + 64) >> 7
        h_coarse = h14 - self.FIX_H_60_DEG
        den = 5 * self.FIX_H_ONE
        q_coarse = n_fine * 128 + (h_coarse * n_coarse * 768 + (den >> 1)) // den
        return np.where(is_fine, q_fine, q_coarse)

    def _proc_cluster_planes(self, r, g, b):
        """Fixed-point pixel chain (replicates proc_pixel()) on 10-bit planes.

        Applies the hard chroma-protect gate, samples the 1D delta LUTs on the
        coarse/fine hue partition and the 2D gain LUTs, then applies delta
        H -> V -> S and reconstructs RGB. Also fills the pixel-intermediate
        caches consumed by the UI readout.
        """
        h14, s11, v10, c10 = self._rgb2hsv_fix(r, g, b)

        # ---- chroma protect: hard pass-through below the threshold ----
        thr = int(np.clip(round(self.chroma_protect * self.PIX_ONE), 0, self.PIX_ONE))
        protect = c10 < thr

        # ---- hue position for the 1D delta LUTs (coarse/fine partition) ----
        h_idx_q6_7 = self._hue_index_q6_7(h14)
        dy_raw = _cluster_sample_delta_lut(self.lut_delta_ybyh.astype(np.int64), h_idx_q6_7)
        dh_raw = _cluster_sample_delta_lut(self.lut_delta_hbyh.astype(np.int64), h_idx_q6_7)
        ds_raw = _cluster_sample_delta_lut(self.lut_delta_sbyh.astype(np.int64), h_idx_q6_7)

        # ---- positions for the 2D gain LUTs (q4_7 hue / q3_7 v / q3_7 s) ----
        hd_idx_q4_7 = (h14 + 4) >> 3
        ys_v_q3_7 = v10
        ys_s_q3_7 = s11 >> 1
        if self.ignore_gain_luts:
            neutral = np.full_like(dy_raw, 127)
            gain_yy = gain_sy = gain_ss = gain_ys = neutral
        else:
            gain_yy = _cluster_sample_gain_lut2d(self.lut_gain_ybyy.astype(np.int64), ys_v_q3_7, hd_idx_q4_7)
            gain_sy = _cluster_sample_gain_lut2d(self.lut_gain_sbyy.astype(np.int64), ys_v_q3_7, hd_idx_q4_7)
            gain_ys = _cluster_sample_gain_lut2d(self.lut_gain_ybys.astype(np.int64), ys_s_q3_7, hd_idx_q4_7)
            gain_ss = _cluster_sample_gain_lut2d(self.lut_gain_sbys.astype(np.int64), ys_s_q3_7, hd_idx_q4_7)

        # ---- delta_h: hue rotation (0.5 deg per raw, Q14) ----
        dh0_q14 = dh_raw * 23 - (dh_raw >> 2)
        dh1_q14 = _cluster_mul_q(dh0_q14, self.gain_h, 8)
        h_new = (h14 + dh1_q14) & (self.FIX_H_ONE - 1)

        # ---- delta_y: additive brightness delta on V ----
        dv0 = _cluster_mul_q(dy_raw, gain_yy, 4)
        dv1 = _cluster_mul_q(dv0, gain_ys, 7)
        dv2 = _cluster_mul_q(dv1, self.gain_y, 11)
        v_new = np.clip(v10 + dv2, 0, self.PIX_ONE)

        # ---- delta_s: multiplicative saturation gain (Q11) ----
        ds0_q11 = (ds_raw << 4) + (ds_raw >> 3)
        ds1_q11 = _cluster_mul_q(ds0_q11, gain_sy, 4)
        ds2_q11 = _cluster_mul_q(ds1_q11, gain_ss, 7)
        ds3_q11 = _cluster_mul_q(ds2_q11, self.gain_s, 11)
        s_gain_q11 = np.maximum(self.FIX_S_ONE + ds3_q11, 0)
        s_new = np.clip(
            (s11 * s_gain_q11 + (1 << (self.FIX_BITS_S - 1))) >> self.FIX_BITS_S, 0, self.FIX_S_ONE
        )

        r2, g2, b2 = self._hsv2rgb_fix(h_new, s_new, v_new)
        r2 = np.where(protect, r, r2)
        g2 = np.where(protect, g, g2)
        b2 = np.where(protect, b, b2)

        # ---- pixel intermediates for the UI readout ----
        dr_y, dr_s, dr_h = self.delta_range
        self._last_delta_y_raw = (dy_raw * float(dr_y) / self.DELTA_Y_RAW_RANGE).copy()
        self._last_delta_s_raw = (ds_raw * float(dr_s) / self.DELTA_S_RAW_RANGE).copy()
        self._last_delta_h_raw = (dh_raw * float(dr_h) / self.DELTA_H_RAW_RANGE).copy()
        self._last_gain_yy = (gain_yy / 127.0).copy()
        self._last_gain_ys = (gain_ys / 127.0).copy()
        self._last_gain_sy = (gain_sy / 127.0).copy()
        self._last_gain_ss = (gain_ss / 127.0).copy()
        self._last_gain_hy = np.ones_like(self._last_gain_yy)
        self._last_gain_hs = np.ones_like(self._last_gain_yy)
        self._last_intermediate_shape = h14.shape
        self._final_delta_y = (dv2 / float(self.PIX_ONE)).copy()
        self._final_delta_s = (s_gain_q11 / float(self.FIX_S_ONE) - 1.0).copy()
        self._final_delta_h = (dh1_q14 * 360.0 / self.FIX_H_ONE).copy()
        return r2, g2, b2

    # ------------------------------------------------------------------
    # LUT sampling helpers
    # ------------------------------------------------------------------
    def _hue_grid(self, n_coarse: int, n_fine: int) -> np.ndarray:
        """Return hue angles in degrees for the point-based hue table.

        Index 0 is 0 deg. The fine segment [0, 60) uses ``n_fine`` intervals,
        the coarse segment [60, 360) uses ``n_coarse`` intervals, and the last
        point duplicates 360 deg (same value as index 0). The returned length
        is ``n_fine + n_coarse + 1``.
        """
        fine = np.linspace(
            0.0, self.HUE_FINE_SPAN_DEG, n_fine + 1, dtype=np.float32)
        coarse = np.linspace(
            self.HUE_FINE_SPAN_DEG,
            self.HUE_FINE_SPAN_DEG + self.HUE_COARSE_SPAN_DEG,
            n_coarse + 1,
            dtype=np.float32,
        )[1:]
        return np.concatenate([fine, coarse])

    @staticmethod
    def _circular_resample(
        old_angles: np.ndarray, new_angles: np.ndarray, old_values: np.ndarray
    ) -> np.ndarray:
        """Resample 1D LUT values by hue angle on a closed 0..360 grid.

        Both angle arrays are expected to be the output of :meth:`_hue_grid`:
        monotonically increasing from 0 to 360 deg with the last value
        mirroring the first one.
        """
        angles = np.asarray(old_angles, dtype=np.float32)
        values = np.asarray(old_values, dtype=np.float32)
        new = np.clip(np.asarray(new_angles, dtype=np.float32), 0.0, 360.0)
        return np.interp(new, angles, values).astype(np.float32)

    def _hue_pos_coarse_fine(self, h_deg: np.ndarray):
        """Map hue to a fractional index in the point-based hue table.

        Index 0 is 0 deg, ``n_fine`` intervals cover [0, 60) and ``n_coarse``
        intervals cover [60, 360). The last point duplicates 360 deg, so the
        closing segment interpolates against it without address wrapping.
        """
        n_coarse = self.n_coarse
        n_fine = self.n_fine
        n_hue = n_coarse + n_fine + 1

        h = np.mod(h_deg, 360.0)
        is_fine = h < self.HUE_FINE_SPAN_DEG
        u_fine = h / self.HUE_FINE_SPAN_DEG * n_fine
        u_coarse = n_fine + (h - self.HUE_FINE_SPAN_DEG) / self.HUE_COARSE_SPAN_DEG * n_coarse
        u = np.where(is_fine, u_fine, u_coarse)

        i0 = np.clip(np.floor(u).astype(np.int32), 0, n_hue - 2)
        i1 = i0 + 1
        f = np.clip(u - i0, 0.0, 1.0).astype(np.float32)
        return i0, i1, f

    # ------------------------------------------------------------------
    # Exe-compatible config dump (rkpq_acm_cluster::load_json key names)
    # ------------------------------------------------------------------
    def dump_exe_json(self, filename: str) -> bool:
        """Write an exe-compatible config for the HW_VOP_CLUSTER CModel demo.

        ``rkpq_acm_cluster::load_json()`` expects ``pq_tuning_param.acm`` to be
        an ARRAY holding C key names (lutDeltaY / lutGainYbyY / yhsGains /
        chromaProtect / ...), which differs from the GUI's own JSON layout.
        Tables are dumped in the raw code domain (S8 delta, gain 127 = 1.0x,
        chromaProtect as a Q10 integer).
        """
        try:
            acm = {
                "lutLensYsh": utl.NoIndent(
                    [int(self.len_y), int(self.len_s), int(self.len_h), int(self.len_hd)]
                ),
                "nbFineH": int(self.n_fine),
                "nbCarseH": int(self.n_coarse),
                "lutDeltaY": utl.NoIndent(np.clip(self.lut_delta_ybyh, -127, 127).astype(int).tolist()),
                "lutDeltaH": utl.NoIndent(np.clip(self.lut_delta_hbyh, -127, 127).astype(int).tolist()),
                "lutDeltaS": utl.NoIndent(np.clip(self.lut_delta_sbyh, -127, 127).astype(int).tolist()),
                "lut2dAxis4hd": 1,
                "lutGainYbyY": utl.NoIndent(np.clip(self.lut_gain_ybyy, -128, 127).astype(int).flatten().tolist()),
                "lutGainSbyY": utl.NoIndent(np.clip(self.lut_gain_sbyy, -128, 127).astype(int).flatten().tolist()),
                "lutGainYbyS": utl.NoIndent(np.clip(self.lut_gain_ybys, -128, 127).astype(int).flatten().tolist()),
                "lutGainSbyS": utl.NoIndent(np.clip(self.lut_gain_sbys, -128, 127).astype(int).flatten().tolist()),
                "enable": 1,
                "chromaProtect": int(np.clip(round(self.chroma_protect * 1023), 0, 1023)),
                "yhsGains": utl.NoIndent(
                    [
                        int(np.clip(self.gain_y, 0, 1023)),
                        int(np.clip(self.gain_h, 0, 1023)),
                        int(np.clip(self.gain_s, 0, 1023)),
                    ]
                ),
            }
            data = {"pq_tuning_param": {"acm": [acm]}}
            json_data = json.dumps(data, indent=4, ensure_ascii=False, cls=utl.CompactArrayEncoder)
            with open(filename, "w") as f:
                f.write(json_data)
            print(f"[ACM] exe config saved to file '{filename}'")
            return True
        except Exception as exc:
            print(f"[ACM] dump exe config failed: {exc}")
            return False


# ---------------------------------------------------------------------------
# AcmImplSwRk
# ---------------------------------------------------------------------------
class AcmImplSwRk(AcmImplBase):
    """ACM implementation matching RK software semantics. len_h2 = 65."""

    def __init__(
        self,
        len_y: int = 9,
        len_s: int = 13,
        len_h: int = 65,
        len_h2: int = 65,
        delta_range: tuple = (0.25, 0.25, 64),
        use_cordic: bool = False,
    ):
        super().__init__(
            len_y=len_y, len_s=len_s, len_h=len_h, len_hd=len_h2, delta_range=delta_range, use_cordic=use_cordic
        )
        self.name = "AcmImplSwRk"
        print("[ACM] created AcmImplSwRk.")


# ---------------------------------------------------------------------------
# AcmImplSwEvideo
# ---------------------------------------------------------------------------
class AcmImplSwEvideo(AcmImplBase):
    """EVideo-style ACM with wider delta mapping range.

    Default delta_range is (1.0, 1.0, 64) (delta_y/s in [-1, 1] of full range, h in [-64, 64] deg).
    Can be switched to 0.25 via set_delta_range(0.25) to match the rk semantics.
    """

    def __init__(
        self,
        len_y: int = 9,
        len_s: int = 13,
        len_h: int = 65,
        len_h2: int = 65,
        delta_range: tuple = (1.0, 1.0, 64),
        use_cordic: bool = False,
    ):
        super().__init__(
            len_y=len_y, len_s=len_s, len_h=len_h, len_hd=len_h2, delta_range=delta_range, use_cordic=use_cordic
        )
        self.name = "AcmImplSwEvideo"
        print("[ACM] created AcmImplSwEvideo.")


# ---------------------------------------------------------------------------
# AcmImplSwVariant
# ---------------------------------------------------------------------------
class AcmImplSwVariant(AcmImplBase):
    """ACM with arbitrary LUT lengths (only constraint: len_h2 <= len_h).

    The 4 len arguments can be changed at runtime via set_len / set_step.
    The current LUT is always re-sampled (bicubic) from the default LUT
    when the length changes; call sync_to_default() to push runtime edits
    back into the default set (bicubic).
    """

    def __init__(
        self,
        len_y: int = 9,
        len_s: int = 13,
        len_h: int = 65,
        len_h2: int = 65,
        delta_range: tuple = (1.0, 1.0, 64),
        use_cordic: bool = False,
    ):
        super().__init__(
            len_y=len_y, len_s=len_s, len_h=len_h, len_hd=len_h2, delta_range=delta_range, use_cordic=use_cordic
        )
        self.name = "AcmImplSwVariant"
        print("[ACM] created AcmImplSwVariant.")

    def do_acm_u8(self, planar_data: np.ndarray, isRgb=False, use_cordic=None):
        if isRgb:
            return self._do_acm_rgb_variant(planar_data, rng=256)
        if use_cordic is None:
            use_cordic = self.use_cordic
        return self._do_acm_yuv_variant(planar_data, depth=8, use_cordic=use_cordic)

    def do_acm_u10(self, planar_data: np.ndarray, isRgb=False, use_cordic=None):
        if isRgb:
            return self._do_acm_rgb_variant(planar_data, rng=1024)
        if use_cordic is None:
            use_cordic = self.use_cordic
        return self._do_acm_yuv_variant(planar_data, depth=10, use_cordic=use_cordic)

    def _do_acm_rgb_variant(self, planar_data: np.ndarray, rng: int) -> np.ndarray:
        """Variant ACM on full-range RGB via the HSV path（RGB/HSV 处理域）。

        与 :meth:`_do_acm_yuv_variant` 语义一致：gain 后置（不在 LUT 归一化时
        乘入）、delta_s 乘性（LUT 归一化到 [0,2]，S'=S·delta_s）、delta_y/h
        按 delta_range 钳位；域转换用 hsv_adjust.py 的 rgb_to_hsv / hsv_to_rgb
        （六边形 HSV，与 BCSH 工具一致的参考实现）。灰阶像素旁路 LUT，直接
        施加 RGB offset（wr/wg/wb，256 为中性）。
        输入 [H,W,3] full-range 整数；返回 [C,H,W]。
        """
        import cv2
        y_max = float(rng - 1)
        dr_y, _dr_s, dr_h = self.delta_range  # delta_s 为乘性，不使用 dr_s 缩放

        # ---- 1. normalize [0,1] ----
        rgb_f = planar_data.astype(np.float32) / y_max
        r = rgb_f[..., 0]
        g = rgb_f[..., 1]
        b = rgb_f[..., 2]
        v0 = np.max(rgb_f, axis=-1)
        m0 = np.min(rgb_f, axis=-1)
        delta_val = v0 - m0

        # ---- 2. gray bypass：LUT 旁路，直接施加 RGB offset ----
        is_gray = delta_val < ACM_HSV_GRAY_THRESHOLD_S
        rgb_offset = np.array(
            [(self.offset_wr - 256) / 512.0,
             (self.offset_wg - 256) / 512.0,
             (self.offset_wb - 256) / 512.0], dtype=np.float32)
        rgb_gray = np.clip(rgb_f + rgb_offset[None, None, :], 0.0, 1.0)

        # ---- 3. RGB -> HSV（hsv_adjust 六边形 HSV：h∈[0,360), s/v∈[0,1]） ----
        h, s, v = rgb_to_hsv(rgb_f)          # h/s/v 均为 (H,W)
        h = np.where(is_gray, 0.0, h)
        s = np.where(is_gray, 0.0, s)

        # ---- 4. 归一化 LUT（gain 后置；delta_s 乘性） ----
        lut_dy = np.clip(self.lut_delta_ybyh.astype(np.float32) / ACM_DELTA_Y_MAX * dr_y, -dr_y, dr_y)
        lut_ds = np.clip(self.lut_delta_sbyh.astype(np.float32) / ACM_DELTA_S_MAX + 1.0, 0.0, 2.0)
        lut_dh = np.clip(self.lut_delta_hbyh.astype(np.float32) / ACM_DELTA_H_MAX * dr_h, -dr_h, dr_h)
        lut_gy_y = self.lut_gain_ybyy.astype(np.float32) / 127.0
        lut_gs_y = self.lut_gain_sbyy.astype(np.float32) / 127.0
        lut_gh_y = self.lut_gain_hbyy.astype(np.float32) / 127.0
        lut_gy_s = self.lut_gain_ybys.astype(np.float32) / 127.0
        lut_gs_s = self.lut_gain_sbys.astype(np.float32) / 127.0
        lut_gh_s = self.lut_gain_hbys.astype(np.float32) / 127.0

        # ---- 5. LUT 索引：h 用 hp=(h+180)%360 对齐 YUV 域 LUT 的 H 轴 ----
        hp_deg = np.mod(h + 180.0, 360.0)
        idx_h = (hp_deg / 360.0 * (self.len_h - 1)).astype(np.float32)      # delta 1D（len_h）
        idx_hd = (hp_deg / 360.0 * (self.len_hd - 1)).astype(np.float32)    # gain 2D 第二轴（len_hd）
        idx_v = (v * (self.len_y - 1)).astype(np.float32)
        idx_s = (s * (self.len_s - 1)).astype(np.float32)
        idx_zeros = np.zeros_like(idx_h)

        # ---- 6. 采样 delta 表（1D，按 H） ----
        _kw = dict(interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
        delta_y = cv2.remap(lut_dy.reshape(1, -1), idx_h, idx_zeros, **_kw)
        delta_s = cv2.remap(lut_ds.reshape(1, -1), idx_h, idx_zeros, **_kw)
        delta_h = cv2.remap(lut_dh.reshape(1, -1), idx_h, idx_zeros, **_kw)

        # ---- 7. 采样 gain 表（2D，按 (V/S, HD)） ----
        if self.ignore_gain_luts:
            gain_yy = np.ones_like(delta_y, dtype=np.float32)
            gain_ys = np.ones_like(delta_y, dtype=np.float32)
            gain_hy = np.ones_like(delta_y, dtype=np.float32)
            gain_sy = np.ones_like(delta_y, dtype=np.float32)
            gain_ss = np.ones_like(delta_y, dtype=np.float32)
            gain_hs = np.ones_like(delta_y, dtype=np.float32)
        else:
            gain_yy = cv2.remap(lut_gy_y, idx_hd, idx_v, **_kw)   # ybyy 按 (V, HD)
            gain_ys = cv2.remap(lut_gs_y, idx_hd, idx_v, **_kw)   # sbyy 按 (V, HD)
            gain_hy = cv2.remap(lut_gh_y, idx_hd, idx_v, **_kw)   # hbyy 按 (V, HD)
            gain_sy = cv2.remap(lut_gy_s, idx_hd, idx_s, **_kw)   # ybys 按 (S, HD)
            gain_ss = cv2.remap(lut_gs_s, idx_hd, idx_s, **_kw)   # sbys 按 (S, HD)
            gain_hs = cv2.remap(lut_gh_s, idx_hd, idx_s, **_kw)   # hbys 按 (S, HD)

        # ---- 8. 中间值缓存（UI 标注 get_pixel_intermediates） ----
        self._last_delta_y_raw = delta_y.copy()
        self._last_delta_s_raw = delta_s.copy()
        self._last_delta_h_raw = delta_h.copy()
        self._last_gain_yy = gain_yy.copy()
        self._last_gain_ys = gain_ys.copy()
        self._last_gain_sy = gain_sy.copy()
        self._last_gain_ss = gain_ss.copy()
        self._last_gain_hy = gain_hy.copy()
        self._last_gain_hs = gain_hs.copy()
        self._last_intermediate_shape = delta_y.shape

        # ---- 9. 合并 delta（gain 后置） ----
        g_y = self.gain_y / 256.0
        g_s = self.gain_s / 256.0
        g_h = self.gain_h / 256.0
        delta_y = np.clip(delta_y * gain_yy * gain_ys * g_y, -dr_y, dr_y)
        delta_s = np.clip(delta_s * gain_sy * gain_ss * g_s, 0.0, 2.0)
        delta_h = np.clip(delta_h * gain_hy * gain_hs * g_h, -dr_h, dr_h)
        self._final_delta_y = delta_y.copy()
        self._final_delta_s = delta_s.copy()
        self._final_delta_h = delta_h.copy()

        # ---- 10. 应用到 HSV ----
        h_new = np.mod(h + delta_h, 360.0)
        s_new = np.clip(s * delta_s, 0.0, 1.0)
        v_new = np.clip(v + delta_y, 0.0, 1.0)

        # ---- 11. HSV -> RGB（hsv_adjust 纯 numpy） ----
        rgb_new = hsv_to_rgb(np.stack([h_new, s_new, v_new], axis=-1))

        # ---- 12. 灰阶合并 ----
        rgb_out_f = np.where(is_gray[..., None], rgb_gray, rgb_new)

        # ---- 13. 量化回整数 [C,H,W] ----
        rgb_q = np.clip(np.rint(rgb_out_f * y_max), 0.0, y_max)
        dtype = np.uint16 if rng > 256 else np.uint8
        rgb_out = np.empty((3, rgb_f.shape[0], rgb_f.shape[1]), dtype=dtype)
        for ch in range(3):
            rgb_out[ch] = rgb_q[..., ch].astype(dtype)
        return rgb_out

    def _do_acm_yuv_variant(self, planar_data: np.ndarray, depth: int, use_cordic: bool):
        """Variant ACM pipeline: gains applied late, delta_s multiplicative."""
        import cv2

        if depth == 10:
            y_max = 1023
            cbcr_center = 512
            s_max = 511 if self.clip_type == 'radial_clip' else 724
        else:
            y_max = 255
            cbcr_center = 128
            s_max = 127 if self.clip_type == 'radial_clip' else 181

        # ---- 1. do yuv2yhs ----
        y = planar_data[0].astype(np.int32)  # [0,255]/[0,1023]
        cb = planar_data[1].astype(np.int32) - cbcr_center  # [-128,127]/[-512,511]
        cr = planar_data[2].astype(np.int32) - cbcr_center  # [-128,127]/[-512,511]

        if use_cordic:
            h_deg, s, _, _ = cordic.cordic_cbcr2hs(cb, cr, depth, 13, 6, False)  # h:[-180, 180], s:[0,181]/[0,724]
            h_rad = np.deg2rad(h_deg)  # [-pi, pi]
        else:
            s = np.rint(np.sqrt(cb * cb + cr * cr)).astype(np.int32) # [0,181]/[0,724]
            h_rad = np.arctan2(cr, cb)  # [-pi, pi]
            h_deg = np.rint(np.rad2deg(h_rad)).astype(np.int32)  # [-180, 180]

        # ---- 2. Normalise LUT tables (apply gain & delta_range upfront) ----
        dr_y, _, dr_h = self.delta_range  # (0.25, 0.25, 64) or (1.0, 1.0, 64)
        lut_dy = np.clip(self.lut_delta_ybyh.astype(np.float32) / ACM_DELTA_Y_MAX * dr_y, -dr_y, dr_y)
        lut_ds = np.clip(self.lut_delta_sbyh.astype(np.float32) / ACM_DELTA_S_MAX + 1.0, 0, 2.0) # [0, 2]
        lut_dh = np.clip(self.lut_delta_hbyh.astype(np.float32) / ACM_DELTA_H_MAX * dr_h, -dr_h, dr_h)
        lut_gy_y = np.clip(self.lut_gain_ybyy.astype(np.float32) / 127.0, -1.0, 1.0)
        lut_gs_y = np.clip(self.lut_gain_sbyy.astype(np.float32) / 127.0, -1.0, 1.0)
        lut_gh_y = np.clip(self.lut_gain_hbyy.astype(np.float32) / 127.0, -1.0, 1.0)
        lut_gy_s = np.clip(self.lut_gain_ybys.astype(np.float32) / 127.0, -1.0, 1.0)
        lut_gs_s = np.clip(self.lut_gain_sbys.astype(np.float32) / 127.0, -1.0, 1.0)
        lut_gh_s = np.clip(self.lut_gain_hbys.astype(np.float32) / 127.0, -1.0, 1.0)

        # ---- 3. Compute remap indices ----
        y_f = y.astype(np.float32) / y_max
        s_f = np.minimum(s.astype(np.float32) / s_max, 1.0)
        h_f = ((h_rad + np.pi) / (2.0 * np.pi)).astype(np.float32)
        idx_y = y_f * (self.len_y - 1)
        idx_s = s_f * (self.len_s - 1)
        idx_h = h_f * (self.len_h - 1)
        idx_hd = h_f * (self.len_hd - 1)
        idx_zeros = np.zeros_like(idx_h)

        # ---- 4. Sample delta tables (1D, indexed by H) → additive deltas ----
        lut_dy = lut_dy.reshape(1, -1) # need to reshape to (1, len_h) for cv2.remap
        lut_ds = lut_ds.reshape(1, -1)
        lut_dh = lut_dh.reshape(1, -1)
        delta_y = cv2.remap(lut_dy, idx_h, idx_zeros, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
        delta_s = cv2.remap(lut_ds, idx_h, idx_zeros, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
        delta_h = cv2.remap(
            lut_dh, idx_h, idx_zeros, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE
        )  # [-64, 64]

        # ---- 5. Sample gain tables (2D, indexed by (Y/S, HD)) ----
        if self.ignore_gain_luts:
            gain_yy = np.ones_like(delta_y, dtype=np.float32)
            gain_ys = np.ones_like(delta_s, dtype=np.float32)
            gain_hy = np.ones_like(delta_h, dtype=np.float32)
            gain_sy = np.ones_like(delta_y, dtype=np.float32)
            gain_ss = np.ones_like(delta_s, dtype=np.float32)
            gain_hs = np.ones_like(delta_h, dtype=np.float32)
        else:
            gain_yy = cv2.remap(lut_gy_y, idx_hd, idx_y, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            gain_ys = cv2.remap(lut_gs_y, idx_hd, idx_y, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            gain_hy = cv2.remap(lut_gh_y, idx_hd, idx_y, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            gain_sy = cv2.remap(lut_gy_s, idx_hd, idx_s, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            gain_ss = cv2.remap(lut_gs_s, idx_hd, idx_s, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            gain_hs = cv2.remap(lut_gh_s, idx_hd, idx_s, interpolation=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)


        # ---- 5b. Save raw intermediate values for UI inspection ----
        self._last_delta_y_raw = delta_y.copy()
        self._last_delta_s_raw = delta_s.copy()
        self._last_delta_h_raw = delta_h.copy()
        self._last_gain_yy = gain_yy.copy()
        self._last_gain_ys = gain_ys.copy()
        self._last_gain_sy = gain_sy.copy()
        self._last_gain_ss = gain_ss.copy()
        self._last_gain_hy = gain_hy.copy()
        self._last_gain_hs = gain_hs.copy()
        self._last_intermediate_shape = delta_y.shape
        # ---- 6. Combine deltas (apply global gains HERE instead of upfront) ----
        g_y = self.gain_y / 256.0
        g_s = self.gain_s / 256.0
        g_h = self.gain_h / 256.0
        delta_y = np.clip(delta_y * gain_yy * gain_ys * g_y, -dr_y, dr_y)
        delta_s = np.clip(delta_s * gain_sy * gain_ss * g_s, 0, 2)  # [0, 2]
        delta_h = np.clip(delta_h * gain_hy * gain_hs * g_h, -dr_h, dr_h)
        self._final_delta_y = delta_y.copy()
        self._final_delta_s = delta_s.copy()
        self._final_delta_h = delta_h.copy()

        # ---- 7. Apply to normalised values ----
        h_deg_new = np.mod(h_deg + delta_h, 360.0) # [0, 360]
        if self.clip_type == "luma_clip":
            y_new = np.clip(y_f + delta_y, 0.0, 1.0)
            h_deg_new = np.mod(h_deg + delta_h, 360.0)
            s_new, s_max_old, s_max_new = self._sat_adjust_triangle(y_f, h_deg, s_f, y_new, h_deg_new)
            s_f = np.clip(s_new * delta_s, 0.0, s_max_new)
            y_f = y_new
        else:
            y_f = np.clip(y_f + delta_y, 0.0, 1.0)
            s_f = np.clip(s_f * delta_s, 0.0, 1.0)

        # ---- 8. Convert back to integer pixel domain ----
        h_deg_new = np.mod(h_deg + delta_h, 360.0)
        h_deg_new = np.where(h_deg_new < 0, h_deg_new + 360.0, h_deg_new)
        s_pix_f = s_f * s_max
        if use_cordic:
            s_pix = np.rint(s_pix_f).astype(np.int32)
            cb, cr = cordic.cordic_hs2cbcr(h_deg_new, s_pix, 8, depth, depth, 13, 6)
        else:
            new_rad = np.deg2rad(h_deg_new)
            new_cb = s_pix_f * np.cos(new_rad)
            new_cr = s_pix_f * np.sin(new_rad)
            cb = np.rint(new_cb).astype(np.int32)
            cr = np.rint(new_cr).astype(np.int32)

        # ---- 9. Final clip ----
        y_out = np.rint(y_f * y_max).astype(np.int32)

        out_dtype = np.uint8 if depth == 8 else np.uint16
        yuv444p_out = np.empty((3, y.shape[0], y.shape[1]), dtype=out_dtype)
        yuv444p_out[0, :, :] = np.clip(y_out, 0, y_max).astype(out_dtype)
        yuv444p_out[1, :, :] = np.clip(cb + cbcr_center, 0, y_max).astype(out_dtype)
        yuv444p_out[2, :, :] = np.clip(cr + cbcr_center, 0, y_max).astype(out_dtype)
        return yuv444p_out

    # ------------------------------------------------------------------
    # extra helper
    def interpolate_from(self, source_acm: AcmImplBase, kernel: np.ndarray = None) -> bool:
        """Interpolate LUT data from another ACM instance.

        Resamples all 9 LUT tables from source_acm to match self's dimensions.
        Both default and current sets are populated.
        """
        if not source_acm.b_lut_ready:
            print("[ACM] Source ACM LUT is not ready!")
            return False

        print(
            f"[ACM] Interpolating LUTs from source: "
            f"y={source_acm.len_y}x{self.len_y}, s={source_acm.len_s}x{self.len_s}, "
            f"h={source_acm.len_h}x{self.len_h}, h2={source_acm.len_hd}x{self.len_hd}"
        )

        # 1D delta LUTs
        if source_acm.len_h != self._default_len_h:
            self._default_lut_delta_ybyh = linear_resize_array_1d(
                source_acm._default_lut_delta_ybyh, self._default_len_h
            )
            self._default_lut_delta_sbyh = linear_resize_array_1d(
                source_acm._default_lut_delta_sbyh, self._default_len_h
            )
            self._default_lut_delta_hbyh = linear_resize_array_1d(
                source_acm._default_lut_delta_hbyh, self._default_len_h
            )
            print(f"[ACM] Updated delta LUT size: {source_acm.len_h} => {self._default_len_h}")
        else:
            self._default_lut_delta_ybyh = source_acm._default_lut_delta_ybyh.copy()
            self._default_lut_delta_sbyh = source_acm._default_lut_delta_sbyh.copy()
            self._default_lut_delta_hbyh = source_acm._default_lut_delta_hbyh.copy()

        # 2D gain LUTs (Y axis)
        self._default_lut_gain_ybyy = bicubic_resize_array_2d(
            source_acm._default_lut_gain_ybyy, self._default_len_y, self._default_len_hd, kernel
        )
        self._default_lut_gain_sbyy = bicubic_resize_array_2d(
            source_acm._default_lut_gain_sbyy, self._default_len_y, self._default_len_hd, kernel
        )
        self._default_lut_gain_hbyy = bicubic_resize_array_2d(
            source_acm._default_lut_gain_hbyy, self._default_len_y, self._default_len_hd, kernel
        )

        # 2D gain LUTs (S axis)
        self._default_lut_gain_ybys = bicubic_resize_array_2d(
            source_acm._default_lut_gain_ybys, self._default_len_s, self._default_len_hd, kernel
        )
        self._default_lut_gain_sbys = bicubic_resize_array_2d(
            source_acm._default_lut_gain_sbys, self._default_len_s, self._default_len_hd, kernel
        )
        self._default_lut_gain_hbys = bicubic_resize_array_2d(
            source_acm._default_lut_gain_hbys, self._default_len_s, self._default_len_hd, kernel
        )

        # Copy gains
        self.gain_y = source_acm.gain_y
        self.gain_s = source_acm.gain_s
        self.gain_h = source_acm.gain_h
        self.offset_wr = source_acm.offset_wr
        self.offset_wg = source_acm.offset_wg
        self.offset_wb = source_acm.offset_wb
        self.is_lut4rgb = source_acm.is_lut4rgb
        self.delta_range = source_acm.delta_range
        self.use_cordic = source_acm.use_cordic
        self.clip_type = source_acm.clip_type
        self.rand_seed = source_acm.rand_seed

        # Propagate default -> current
        self._resample_default_to_current(method="bicubic")
        self.b_lut_ready = True
        print("[ACM] Interpolation completed successfully.")
        return True


# ---------------------------------------------------------------------------
# CLI entry
# ---------------------------------------------------------------------------
def main() -> None:
    """Command-line entry for ACM LUT verify / dump.

    Reads a YUV444 planar image, loads (or generates) a LUT, applies ACM
    and writes the result back as a planar YUV file, then dumps the
    effective config and LUT preview.
    """
    parser = argparse.ArgumentParser(exit_on_error=False)
    parser.add_argument("-i", "--input", default="", type=str, help="输入图像文件，yuv444p格式")
    parser.add_argument("-o", "--output", default="", type=str, help="输出图像文件")
    parser.add_argument("-c", "--config", default="", type=str, help=".json 配置文件")
    parser.add_argument("-w", "--width", default=1920, type=int, help="图像宽度, 默认 1920")
    parser.add_argument("-g", "--height", default=1080, type=int, help="图像高度, 默认 1080")
    parser.add_argument("-s", "--step", type=float, nargs='+', help="LUT step 数组, 4 个元素")
    parser.add_argument("-l", "--len", type=int, nargs='+', help="LUT len 数组, 4 个元素")
    parser.add_argument("-G", "--gain", type=int, nargs='+', help="LUT gain 数组, 3 个元素")
    parser.add_argument("-n", "--iter_num", default=13, type=int, help="Cordic 迭代次数, 默认: 13")
    parser.add_argument("-b", "--increase_bits", default=3, type=int, help="Cordic S 定点提示精度, 默认: 3")
    parser.add_argument("-uv", "--uv", type=int, nargs='+', help="传入U/V数值测试Cordic结果")
    parser.add_argument("-hs", "--hs", type=int, nargs='+', help="传入H/S数值测试Cordic结果")
    parser.add_argument("-t", "--type", default=0, type=int, help="算法类型")
    args, _ = parser.parse_known_args()

    # DEF_OUT_DIR = "V:/hwpq_verify_data/vop_robin_fpga_verify_acm/test_var_lut"
    DEF_OUT_DIR = "D:/RkDefaultDumpData"
    H = args.height
    W = args.width
    infile = (
        "V:/hwpq_verify_data/vop_robin_fpga_verify_acm/input_1920x1080_yuv444p_601F.yuv"
        if args.input == ""
        else args.input
    )
    outfile = f"{DEF_OUT_DIR}/out_acm_1920x1080_yuv444p_601F.yuv" if args.output == "" else args.output
    cfgfile = (
        "G:/Codes/gerrit_projects/hwpq_verify/data/tmp_acm_config.json" if args.config == "" else args.config
    )

    ## read YUV444 planar (Y | Cb | Cr)
    data = np.fromfile(infile, np.uint8)
    img = np.zeros((3, H, W), dtype=np.uint8)
    img[0, :, :] = data[0 : H * W * 1].reshape(H, W)
    img[1, :, :] = data[H * W * 1 : H * W * 2].reshape(H, W)
    img[2, :, :] = data[H * W * 2 : H * W * 3].reshape(H, W)

    if args.type == 1:
        acm = AcmImplSwRk()
    elif args.type == 2:
        acm = AcmImplSwEvideo()
    elif args.type == 3:
        acm = AcmImplSwVariant()
    else:
        acm = AcmImplHwRk()

    if cfgfile != "":
        ret = acm.load_json(cfgfile)
        if not ret:
            print("[ACM] load config failed.")
            exit(ret)
    else:
        acm.set_len(9, 13, 65, 17)
        acm.gen_test_config(False)

    if args.step:
        acm.set_step(args.step[0], args.step[1], args.step[2], args.step[3])
    elif args.len:
        acm.set_len(args.len[0], args.len[1], args.len[2], args.len[3])
    if args.gain:
        acm.set_global_gains(args.gain[0], args.gain[1], args.gain[2])

    out = acm.do_acm_u8(img)

    ## write planar Y then Cb then Cr (same layout as input file)
    out.tofile(outfile)  # shape is already [C,H,W] (planar)
    print(f"[ACM] done. write output file to {outfile}")

    acm.dump_json(f"{DEF_OUT_DIR}/acm_var_config_len_y{acm.len_y}_s{acm.len_s}" f"_h{acm.len_h}_{acm.len_hd}.json")
    acm.dump_luts(DEF_OUT_DIR)
    utl.run_cmd(f"cp {infile} {DEF_OUT_DIR}")


if __name__ == '__main__':
    main()

    # b_strict = True
    # seed = 114517
    # acm = AcmImplSwRk(9, 13, 65, 65)
    # acm.gen_test_config(b_strict, seed)

    # kernel = np.array([1, 4, 6, 4, 1])
    # kernel = np.outer(kernel, kernel)
    # kernel = kernel / kernel.sum()
    # print("kernel: \n", kernel)

    # acm.set_len(9, 13, 65, 17, kernel)
    # if b_strict:
    #     acm.dump_json(
    #         f"acm_var_config_len_y{acm.len_y}_s{acm.len_s}_h{acm.len_h}"
    #         f"_hd{acm.len_hd}_strict_rand{seed}_kernel.json"
    #     )
    # else:
    #     acm.dump_json(f"acm_var_config_len_y{acm.len_y}_s{acm.len_s}_h{acm.len_h}" f"_hd{acm.len_hd}_rand{seed}.json")
