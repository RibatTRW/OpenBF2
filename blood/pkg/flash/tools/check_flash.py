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


def strip_action_tags(body: bytes, pos: int, end: int) -> bytes:
    """Removes DoAction (12) and DoInitAction (59) tags (recursing into DefineSprite 39)
    so flash-draw compares pure timeline, shapes, bitmaps, text, buttons and masks
    without ActionScript execution (which belongs to F1)."""
    out = bytearray()
    while pos + 2 <= end:
        hdr = int.from_bytes(body[pos:pos+2], "little")
        tag = hdr >> 6
        length = hdr & 0x3F
        hdr_len = 2
        if length == 0x3F:
            length = int.from_bytes(body[pos+2:pos+6], "little")
            hdr_len = 6
        body_start = pos + hdr_len
        body_end = body_start + length
        if tag in (12, 59):
            pass
        elif tag == 39:  # DefineSprite
            sprite_hdr = body[body_start:body_start+4]
            inner = strip_action_tags(body, body_start + 4, body_end)
            payload = sprite_hdr + inner
            if len(payload) < 0x3F:
                out += ((39 << 6) | len(payload)).to_bytes(2, "little")
            else:
                out += ((39 << 6) | 0x3F).to_bytes(2, "little")
                out += len(payload).to_bytes(4, "little")
            out += payload
        else:
            out += body[pos:body_end]
        pos = body_end
        if tag == 0:
            break
    return bytes(out)


def prepare_swf(raw: bytes, for_cpp: bool, strip_actions: bool) -> bytes:
    is_cws = raw[:3] == b"CWS"
    body = zlib.decompress(raw[8:]) if is_cws else raw[8:]
    if strip_actions:
        # Skip SWF RECT + 2-byte fps + 2-byte frame_count
        nbits = (body[0] >> 3) & 0x1F
        rect_bytes = (5 + 4 * nbits + 7) // 8
        tag_start = rect_bytes + 4
        new_body = body[:tag_start] + strip_action_tags(body, tag_start, len(body))
        new_len = (len(new_body) + 8).to_bytes(4, "little")
        if is_cws and not for_cpp:
            return b"CWS" + raw[3:4] + new_len + zlib.compress(new_body)
        return b"FWS" + raw[3:4] + new_len + new_body
    if is_cws and for_cpp:
        return b"FWS" + raw[3:8] + body
    return raw


def extract_movies(data_dir: pathlib.Path, out_dir: pathlib.Path, strip_actions: bool):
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
                blood_swf = out_dir / f"blood_{safe}"
                cpp_swf = out_dir / f"cpp_{safe}"
                blood_swf.write_bytes(prepare_swf(raw, for_cpp=False, strip_actions=strip_actions))
                cpp_swf.write_bytes(prepare_swf(raw, for_cpp=True, strip_actions=strip_actions))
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
    p.add_argument("--keep-actions", action="store_true", help="keep DoAction/DoInitAction tags")
    args = p.parse_args()

    work = pathlib.Path(args.work) if args.work else pathlib.Path(tempfile.mkdtemp(prefix="flash-check-"))
    movies = extract_movies(pathlib.Path(args.data), work / "swfs", strip_actions=not args.keep_actions)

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
