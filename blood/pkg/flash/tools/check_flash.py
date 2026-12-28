#!/usr/bin/env python3
"""Compares blood/pkg/flash against the C++ gameswf oracle on all BF2 and PR menu movies.

Usage:
    python3 blood/pkg/flash/tools/check_flash.py --oracle <path> --blood-bin <path> [--frames 20] [--work <dir>]
"""
import argparse
import pathlib
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

ARCHIVES = [
    ("bf2", "mods/pr/content/bf2menu_client.zip"),
    ("pr", "mods/pr/content/menu_client.zip"),
]


def decompress_cws_for_cpp(raw: bytes) -> bytes:
    """gameswf in BF2 has TU_CONFIG_LINK_TO_ZLIB=0, so CWS must be decompressed to FWS for the C++ oracle."""
    if raw[:3] == b"CWS":
        body = zlib.decompress(raw[8:])
        return b"FWS" + raw[3:8] + body
    return raw


def extract_movies(data_dir: pathlib.Path, out_dir: pathlib.Path):
    movies = []
    out_dir.mkdir(parents=True, exist_ok=True)
    for label, rel in ARCHIVES:
        zp = data_dir / rel
        if not zp.is_file():
            sys.exit(f"missing archive: {zp}")
        with zipfile.ZipFile(zp) as z:
            for name in sorted(z.namelist()):
                if not name.lower().endswith(".swf"):
                    continue
                raw = z.read(name)
                safe = f"{label}_{name.replace('/', '_')}"
                blood_swf = out_dir / safe
                blood_swf.write_bytes(raw)
                if raw[:3] == b"CWS":
                    cpp_swf = out_dir / f"fws_{safe}"
                    cpp_swf.write_bytes(decompress_cws_for_cpp(raw))
                else:
                    cpp_swf = blood_swf
                movies.append((f"{label}:{name}", blood_swf, cpp_swf))
    return movies


def run_player(exe: pathlib.Path, swf: pathlib.Path, frames: int):
    t0 = time.perf_counter_ns()
    r = subprocess.run([str(exe), str(swf), str(frames)], capture_output=True, text=True, errors="replace", timeout=120)
    dt = time.perf_counter_ns() - t0
    if r.returncode != 0:
        raise RuntimeError(f"{exe.name} failed ({r.returncode}) on {swf.name}: {r.stderr.strip()}")
    return r.stdout.splitlines(), dt


def compare_outputs(cpp_lines, blood_lines):
    diffs = []
    n = max(len(cpp_lines), len(blood_lines))
    for i in range(n):
        c = cpp_lines[i] if i < len(cpp_lines) else "<EOF>"
        b = blood_lines[i] if i < len(blood_lines) else "<EOF>"
        if c != b:
            diffs.append((i + 1, c, b))
            if len(diffs) >= 10:
                break
    total_diffs = sum(
        1 for i in range(n)
        if (cpp_lines[i] if i < len(cpp_lines) else None) != (blood_lines[i] if i < len(blood_lines) else None)
    )
    return total_diffs, diffs


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--oracle", required=True)
    p.add_argument("--blood-bin", required=True)
    p.add_argument("--data", default=str(pathlib.Path.home() / "Games/openbf2-blood/game/pr-gaza2"))
    p.add_argument("--frames", type=int, default=20)
    p.add_argument("--work", default=None)
    args = p.parse_args()

    work = pathlib.Path(args.work) if args.work else pathlib.Path(tempfile.mkdtemp(prefix="flash-check-"))
    movies = extract_movies(pathlib.Path(args.data), work / "swfs")

    total_lines = 0
    total_diffs = 0
    for label, blood_swf, cpp_swf in movies:
        cpp_lines, cpp_ns = run_player(pathlib.Path(args.oracle), cpp_swf, args.frames)
        blood_lines, blood_ns = run_player(pathlib.Path(args.blood_bin), blood_swf, args.frames)
        ndiffs, sample = compare_outputs(cpp_lines, blood_lines)
        total_lines += max(len(cpp_lines), len(blood_lines))
        total_diffs += ndiffs
        status = "MATCH" if ndiffs == 0 else f"DIFF({ndiffs})"
        print(f"{label:45s} cpp={len(cpp_lines):5d} ({cpp_ns/1e6:5.1f}ms) blood={len(blood_lines):5d} ({blood_ns/1e6:5.1f}ms) -> {status}")
        for line_no, c, b in sample[:5]:
            print(f"  line {line_no}:")
            print(f"    C++  : {c}")
            print(f"    Blood: {b}")

    print(f"\nTOTAL: {len(movies)} movies, {args.frames} frames each, {total_lines} lines compared, {total_diffs} differences")
    sys.exit(0 if total_diffs == 0 else 1)


if __name__ == "__main__":
    main()
