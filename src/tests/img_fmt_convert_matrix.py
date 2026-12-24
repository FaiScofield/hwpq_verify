# -*- coding: utf-8 -*-
"""pixfmt 格式矩阵转换命令脚本。

功能：
  - 输入一个 RGB 或 YUV raw 帧及格式，生成同族全部目标格式的转换命令并调用
    test_verify_com.exe 执行；
  - 输入/输出图像的解析、转换与读写全部由 test_verify_com.exe 完成，本脚本
    不读取、不解析、不写入任何图像数据；
  - 输出文件名由 test_verify_com.exe 生成（verify_out_<W>x<H>_<fmt>.<ext>）；
  - 命令显式传入 --dup 1 --ddn 1（PIXFMT_DITHER_SCALE）；
  - 输入为 RGB 时输出全部 24 种 RGB 格式，输入为 YUV 时输出全部 50 种 YUV 格式
    以及 8 种支持 tile4x4 布局的 YUV 格式；
  - 输出目录写入 manifest_<family>.json 结果总结文件（manifest_rgb.json / manifest_yuv.json），
    每条结果列出输出文件名及 MD5 值（output_file / md5）；
  - --copy_input 会把输入文件原样拷贝到输出目录（普通文件拷贝，不涉及图像处理）。
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]

# 与 src/pixfmt/pixfmt_cvt.h 中 pixfmt_dither_method_e 保持一致
DITHER_SHIFT = 0
DITHER_SCALE = 1      # PIXFMT_DITHER_SCALE
DITHER_FILL_MSB = 2
DITHER_ROUND_SHIFT = 3

# 与 src/pixfmt/pixfmt.c 中 g_pixfmt_attr_table 保持一致
# 每项为 (传给 -F 的规范格式名, (其他可用于 -f 的名称/短名/别名...))
RGB_FORMATS: list[tuple[str, tuple[str, ...]]] = [
    ("rgb888", ("rgb24", "rgb")),
    ("bgr888", ("bgr24", "bgr")),
    ("rgba8888", ("rgba32", "rgba")),
    ("bgra8888", ("bgra32", "bgra")),
    ("argb8888", ("argb32", "argb")),
    ("abgr8888", ("abgr32", "abgr")),
    ("rgb10l", ()),
    ("rgba10l", ()),
    ("rgb332", ()),
    ("bgr233", ()),
    ("rgb565", ()),
    ("bgr565", ()),
    ("rgba5551", ()),
    ("abgr1555", ()),
    ("rgba4444", ()),
    ("abgr4444", ()),
    ("rgba1010102", ()),
    ("bgra1010102", ()),
    ("argb2101010", ()),
    ("abgr2101010", ()),
    ("rgb888p", ("rgb888_p", "rgb_planar")),
    ("rgba888p", ("rgba888_p",)),
    ("rgb10lp", ("rgb_10lp",)),
    ("rgba10lp", ("rgba_10lp",)),
]

YUV_FORMATS: list[tuple[str, tuple[str, ...]]] = [
    # 444
    ("yuv444i8", ("vu24", "yuv444i_vu24")),
    ("yuv444i10bp", ("vu30", "yuv444i_vu30")),
    ("uyv444i10bpl", ("xv30", "yuv444i_xv30")),
    ("yuv444i10l", ("yuv444i10l", "yuv444i_10lsb")),
    ("yuv444p8", ("yu24", "yuv444p_yu24")),
    ("yvu444p8", ("yv24", "yuv444p_yv24")),
    ("yuv444p10l", ("yuv444p10l", "yuv444p_10lsb")),
    ("yuv444sp8", ("nv24", "yuv444sp_nv24")),
    ("yvu444sp8", ("nv42", "yuv444sp_nv42")),
    ("yuv444sp10bp", ("nv30", "yuv444sp_nv30")),
    ("yuv444sp10l", ("yuv444sp10l", "yuv444sp_10lsb")),
    ("yuv444sp8_tile4x4", ("nv24_tile4x4",)),
    ("yuv444sp10bp_tile4x4", ("nv30_tile4x4",)),
    # 422
    ("yuyv422i8", ("yuyv", "yuv422i_yuyv")),
    ("yvyu422i8", ("yvyu", "yuv422i_yvyu")),
    ("uyvy422i8", ("uyvy", "yuv422i_uyvy")),
    ("vyuy422i8", ("vyuy", "yuv422i_vyuy")),
    ("yuyv422i10m", ("y210", "yuv422i_y210")),
    ("yvyu422i10m", ("yvyu422i10m", "yuv422i_yvyu10m")),
    ("uyvy422i10m", ("uyvy422i10m", "yuv422i_uyvy10m")),
    ("vyuy422i10m", ("vyuy422i10m", "yuv422i_vyuy10m")),
    ("yuyv422i12m", ("y212", "yuv422i_y212")),
    ("yuyv422i16", ("y216", "yuv422i_y216")),
    ("yuv422p8", ("yu16", "yuv422p_yu16")),
    ("yvu422p8", ("yv16", "yuv422p_yv16")),
    ("yuv422p10l", ("yuv422p10l", "yuv422p_10lsb")),
    ("yuv422sp8", ("nv16", "yuv422sp_nv16")),
    ("yvu422sp8", ("nv61", "yuv422sp_nv61")),
    ("yuv422sp10bp", ("nv20", "yuv422sp_nv20")),
    ("yuv422sp10l", ("yuv422sp10l", "yuv422sp_10lsb")),
    ("yuv422sp8_tile4x4", ("nv16_tile4x4",)),
    ("yuv422sp10bp_tile4x4", ("nv20_tile4x4",)),
    # 420
    ("yuv420i_legacy", ("yuv420i",)),
    ("yuv420p8", ("yu12", "yuv420p_yu12")),
    ("yvu420p8", ("yv12", "yuv420p_yv12")),
    ("yuv420p10l", ("yuv420p10l", "yuv420p_10lsb")),
    ("yuv420sp8", ("nv12", "yuv420sp_nv12")),
    ("yvu420sp8", ("nv21", "yuv420sp_nv21")),
    ("yuv420sp10bp", ("nv15", "yuv420sp_nv15")),
    ("yuv420sp10l", ("yuv420sp10l", "yuv420sp_10lsb")),
    ("yuv420sp8_tile4x4", ("nv12_tile4x4",)),
    ("yuv420sp10bp_tile4x4", ("nv15_tile4x4",)),
    # 411 / 410
    ("yuv411p8", ("yu11", "yuv411p_yu11")),
    ("yvu411p8", ("yv11", "yuv411p_yv11")),
    ("yuv410p8", ("yuv9", "yuv410p_yuv9")),
    ("yvu410p8", ("yvu9", "yuv410p_yvu9")),
    # 400
    ("yuv400r1bp", ("y1bp",)),
    ("yuv400r2bp", ("y2bp",)),
    ("yuv400r4bp", ("y4bp",)),
    ("yuv400r8", ("y8", "gray")),
    ("yuv400r10l", ("y10l", "gray10l")),
    ("yuv400r12l", ("y12l",)),
    ("yuv400r16", ("y16",)),
    ("yuv400y10bp", ("y10bp", "yuv400_y10bp", "gray10bp")),
    ("yuv400r8_tile4x4", ("y8_tile4x4",)),
    ("yuv400y10bp_tile4x4", ("y10bp_tile4x4",)),
    # 044 chroma only
    ("yuv044uv88", ("uv88", "yuv044_uv88")),
    ("yuv044vu88", ("vu88", "yuv044_vu88")),
]

# 旧 common_verify_imgfmt 名称/数值码兼容，仅用于判断输入格式所属族
LEGACY_ALIAS = {
    "rgb101010l": "rgb10l",
    "rgb10l_planar": "rgb10lp",
}

LEGACY_CODE_TO_NAME = {
    0x0: "rgb888",
    0x1: "rgba8888",
    0x2: "rgb888p",
    0x3: "yuv444p8",
    0x4: "yuv444sp8",
    0x5: "yuv444i8",
    0x6: "yuv422p8",
    0x7: "yuv422sp8",
    0x8: "yuv420p8",
    0x9: "yuv420sp8",
    0xA: "yuv400r8",
    0x10: "rgb10l",
    0x12: "rgb10lp",
    0x13: "yuv444p10l",
    0x14: "yuv444sp10l",
    0x15: "yuv444i10l",
    0x16: "yuv422p10l",
    0x17: "yuv422sp10l",
    0x18: "yuv420p10l",
    0x19: "yuv420sp10l",
    0x1A: "yuv400r10l",
    0x21: "abgr2101010",
    0x24: "yuv444sp10bp",
    0x25: "yuv444i10bp",
    0x27: "yuv422sp10bp",
    0x29: "yuv420sp10bp",
    0x2A: "yuv400y10bp",
    0x34: "yuv444sp8_tile4x4",
    0x37: "yuv422sp8_tile4x4",
    0x39: "yuv420sp8_tile4x4",
    0x3A: "yuv400r8_tile4x4",
    0x44: "yuv444sp10bp_tile4x4",
    0x47: "yuv422sp10bp_tile4x4",
    0x49: "yuv420sp10bp_tile4x4",
}


def _build_name_sets() -> tuple[set[str], set[str]]:
    """收集 RGB/YUV 两族可用于输入 -f 的全部格式名称。"""
    rgb_names: set[str] = set()
    yuv_names: set[str] = set()
    for name, aliases in RGB_FORMATS:
        rgb_names.add(name)
        rgb_names.update(aliases)
    for name, aliases in YUV_FORMATS:
        yuv_names.add(name)
        yuv_names.update(aliases)
    return rgb_names, yuv_names


RGB_NAMES, YUV_NAMES = _build_name_sets()


def detect_family(src_fmt: str) -> str:
    """判断输入格式属于 RGB 还是 YUV 族。"""
    name = src_fmt.strip().lower()
    if name in LEGACY_ALIAS:
        name = LEGACY_ALIAS[name]

    candidates = [name]
    matched = re.fullmatch(r"(.+)_(?:tile4x4|fbc\d+x\d+)", name)
    if matched:
        candidates.append(matched.group(1))
    for cand in candidates:
        if cand in RGB_NAMES:
            return "RGB"
        if cand in YUV_NAMES:
            return "YUV"

    try:
        code = int(name, 0)
    except ValueError:
        code = None
    if code in LEGACY_CODE_TO_NAME:
        return detect_family(LEGACY_CODE_TO_NAME[code])
    raise ValueError(f"unknown input format: {src_fmt}")


def resolve_exe(exe_arg: str | None) -> Path:
    """解析 test_verify_com 可执行文件路径。"""
    if exe_arg:
        exe = Path(exe_arg).expanduser().resolve()
        if not exe.is_file():
            raise FileNotFoundError(f"test_verify_com.exe not found: {exe}")
        return exe

    candidates = [
        REPO_ROOT / "output" / "bin" / "test_verify_com.exe",
        REPO_ROOT / "output" / "bin" / "test_verify_com",
    ]
    for cand in candidates:
        if cand.is_file():
            return cand
    found = shutil.which("test_verify_com.exe") or shutil.which("test_verify_com")
    if found:
        return Path(found)
    raise FileNotFoundError(
        "test_verify_com.exe not found; build it with project/build_win32_mingw.cmd or pass --exe"
    )


def extract_error_lines(logs: str, limit: int = 6) -> list[str]:
    """提取 test_verify_com 输出中的错误行，避免打印整段配置日志。"""
    picked: list[str] = []
    for line in logs.splitlines():
        text = line.strip()
        low = text.lower()
        if text.startswith("E ") or "error" in low or "failed" in low or "unsupported" in low:
            picked.append(text)
            if len(picked) >= limit:
                break
    if picked:
        return picked
    lines = [ln.rstrip() for ln in logs.splitlines() if ln.strip()]
    return lines[-limit:]


def snapshot_outputs(out_dir: Path) -> dict[str, tuple[int, int]]:
    """记录输出目录内文件的状态 (mtime_ns, size)，用于定位命令生成的输出文件。"""
    snapshot: dict[str, tuple[int, int]] = {}
    for path in out_dir.iterdir():
        if path.is_file():
            st = path.stat()
            snapshot[path.name] = (st.st_mtime_ns, st.st_size)
    return snapshot


def find_new_output(before: dict[str, tuple[int, int]], after: dict[str, tuple[int, int]]) -> str | None:
    """找出命令执行后新增或被改写的输出文件名。"""
    changed = [name for name, state in after.items() if before.get(name) != state]
    if len(changed) == 1:
        return changed[0]
    if changed:
        return max(changed, key=lambda name: after[name][0])
    return None


def calc_md5(path: Path) -> str:
    """分块计算文件的 MD5 值。"""
    digest = hashlib.md5()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run_convert(
    exe: Path,
    input_file: Path,
    width: int,
    height: int,
    src_fmt: str,
    out_dir: Path,
    dst_fmt: str,
    quiet: bool,
) -> tuple[str, int, str]:
    """构造并执行一条 test_verify_com.exe 格式转换命令。"""
    cmd = [
        str(exe),
        "-i",
        str(input_file),
        "-w",
        str(width),
        "-g",
        str(height),
        "-f",
        src_fmt,
        "-o",
        str(out_dir),
        "-F",
        dst_fmt,
        "--dup",
        str(DITHER_SCALE),
        "--ddn",
        str(DITHER_SCALE),
    ]
    cmd_line = subprocess.list2cmdline(cmd)
    if not quiet:
        print("+ " + cmd_line)
    proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    logs = (proc.stdout or "") + (proc.stderr or "")
    return cmd_line, proc.returncode, logs


def main(argv: list[str] | None = None) -> int:
    """解析参数并对同族全部格式执行 test_verify_com.exe 转换命令。"""
    parser = argparse.ArgumentParser(
        description="生成并执行 test_verify_com.exe 的同族格式矩阵转换命令"
    )
    parser.add_argument("input", help="输入 raw 帧文件（仅作为命令参数，不由脚本解析）")
    parser.add_argument("-w", "--width", type=int, required=True, help="图像宽度（像素）")
    parser.add_argument("-g", "--height", type=int, required=True, help="图像高度（像素）")
    parser.add_argument(
        "-f", "--format", dest="src_fmt", required=True,
        help="输入格式名/别名，如 rgb888 / nv12 / yuv420p10l",
    )
    parser.add_argument(
        "-o", "--output-dir", default=None,
        help="输出目录；默认 <输入文件名>_matrix",
    )
    parser.add_argument(
        "--copy_input", "--copy-input", dest="copy_input", action="store_true",
        help="把输入文件原样拷贝到输出目录",
    )
    parser.add_argument(
        "--exe", default=None,
        help="test_verify_com.exe 路径；默认使用 output/bin/test_verify_com.exe",
    )
    parser.add_argument("--quiet", action="store_true", help="不打印每条转换命令")
    args = parser.parse_args(argv)

    input_file = Path(args.input).resolve()
    if not input_file.is_file():
        print(f"ERROR: input file not found: {input_file}", file=sys.stderr)
        return 2
    if args.width <= 0 or args.height <= 0:
        print("ERROR: width/height must be > 0", file=sys.stderr)
        return 2

    try:
        exe = resolve_exe(args.exe)
    except FileNotFoundError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    try:
        family = detect_family(args.src_fmt)
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    formats = RGB_FORMATS if family == "RGB" else YUV_FORMATS
    out_dir = (
        Path(args.output_dir).resolve()
        if args.output_dir
        else input_file.with_name(input_file.stem + "_matrix")
    )
    if out_dir.exists() and not out_dir.is_dir():
        print(f"ERROR: output path is not a directory: {out_dir}", file=sys.stderr)
        return 2
    out_dir.mkdir(parents=True, exist_ok=True)

    if not args.quiet:
        print(f"input: {input_file}")
        print(f"format: {args.src_fmt} ({family}), {args.width}x{args.height}")
        print(f"exe: {exe}")
        print(f"output dir: {out_dir}")
        print("")

    failed: list[tuple[str, int, str]] = []
    results: list[dict] = []
    for idx, (dst_fmt, _aliases) in enumerate(formats, 1):
        before = snapshot_outputs(out_dir)
        cmd_line, ret, logs = run_convert(
            exe, input_file, args.width, args.height, args.src_fmt, out_dir, dst_fmt, args.quiet
        )
        output_name = find_new_output(before, snapshot_outputs(out_dir)) if ret == 0 else None
        result = {
            "name": dst_fmt,
            "family": family,
            "returncode": ret,
            "status": "ok" if ret == 0 else "failed",
            "command": cmd_line,
        }
        if output_name:
            result["output_file"] = output_name
            result["md5"] = calc_md5(out_dir / output_name)
        if ret != 0:
            failed.append((dst_fmt, ret, logs))
            result["errors"] = extract_error_lines(logs)
            print(f"[{idx:02d}/{len(formats)}] FAIL {dst_fmt} (ret={ret})", file=sys.stderr)
        elif not args.quiet:
            print(f"[{idx:02d}/{len(formats)}] OK   {dst_fmt}")
        results.append(result)

    if args.copy_input:
        dst_copy = out_dir / input_file.name
        try:
            if dst_copy.resolve() != input_file.resolve():
                shutil.copy2(input_file, dst_copy)
                if not args.quiet:
                    print(f"copied input: {input_file} -> {dst_copy}")
            elif not args.quiet:
                print(f"skip copy input: target is the input file itself ({dst_copy})")
        except OSError as exc:
            print(f"WARN: copy input failed: {exc}", file=sys.stderr)

    manifest = {
        "input": {
            "file": str(input_file),
            "format": args.src_fmt,
            "family": family,
            "width": args.width,
            "height": args.height,
        },
        "exe": str(exe),
        "output_dir": str(out_dir),
        "copy_input": args.copy_input,
        "total": len(formats),
        "succeeded": len(formats) - len(failed),
        "failed": len(failed),
        "results": results,
    }
    manifest_path = out_dir / f"manifest_{family.lower()}.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")

    print("")
    print(f"executed {len(formats)} commands in {out_dir}")
    print(
        f"  {family} formats: {len(formats)}, succeeded: {len(formats) - len(failed)}, "
        f"failed: {len(failed)}"
    )
    print(f"  manifest: {manifest_path}")
    if failed:
        for dst_fmt, ret, logs in failed:
            print(f"--- {dst_fmt} ret={ret} ---", file=sys.stderr)
            for line in extract_error_lines(logs):
                print(line, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
