#!/usr/bin/env python3
"""Compares blood/pkg/flash/clips against the C++ gameswf classes on the shipped menu movies
and on a made-up call script. Uses the same command language for tools/clips_oracle.cpp and
blood/pkg/flash/clips/tool.blood.

Usage: python3 check_clips.py --oracle <clips_oracle> --blood-bin <clips_tool> [--work DIR]
"""
import argparse
import pathlib
import subprocess
import sys
import zipfile
import zlib

ARCHIVES = [
    ("bf2", "mods/pr/content/bf2menu_client.zip"),
    ("pr", "mods/pr/content/menu_client.zip"),
]

def strip_action_tags(body: bytes, pos: int, end: int) -> bytes:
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
        elif tag == 39:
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

def prepare_swf(raw: bytes) -> bytes:
    is_cws = raw[:3] == b"CWS"
    body = zlib.decompress(raw[8:]) if is_cws else raw[8:]
    nbits = (body[0] >> 3) & 0x1F
    rect_bytes = (5 + 4 * nbits + 7) // 8
    tag_start = rect_bytes + 4
    new_body = body[:tag_start] + strip_action_tags(body, tag_start, len(body))
    new_len = (len(new_body) + 8).to_bytes(4, "little")
    return b"FWS" + raw[3:4] + new_len + new_body

def swf_header(body: bytes):
    nbits = (body[0] >> 3) & 0x1F
    rect_bytes = (5 + 4 * nbits + 7) // 8
    fps = int.from_bytes(body[rect_bytes:rect_bytes+2], "little") / 256.0
    return fps

def extract_movies(data_dir: pathlib.Path, work: pathlib.Path):
    movies = []
    out_dir = work / "swfs"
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
                body = zlib.decompress(raw[8:]) if raw[:3] == b"CWS" else raw[8:]
                fps = swf_header(body)
                fws = prepare_swf(raw)
                fn = f"{label}_{name.replace('/', '_')}"
                path = out_dir / fn
                path.write_bytes(fws)
                movies.append((f"{label}:{name}", path, fps))
    return movies

def run_pair(oracle, blood_bin, swf, commands, work, tag):
    cmd_path = work / f"cmds_{tag}.txt"
    cmd_path.write_text(commands)
    cpp = subprocess.run([str(oracle), str(swf), str(cmd_path)], capture_output=True, text=True, errors="replace", timeout=120)
    blood = subprocess.run([str(blood_bin), str(swf), str(cmd_path)], capture_output=True, text=True, errors="replace", timeout=120)
    if cpp.returncode != 0:
        raise RuntimeError(f"cpp oracle failed on {swf.name}: {cpp.stderr[:300]}")
    if blood.returncode != 0:
        raise RuntimeError(f"blood tool failed on {swf.name}: {blood.stderr[:300]}")
    return cpp.stdout.splitlines(), blood.stdout.splitlines()

def compare(cpp_lines, blood_lines):
    n = max(len(cpp_lines), len(blood_lines))
    diffs = []
    for i in range(n):
        c = cpp_lines[i] if i < len(cpp_lines) else "<EOF>"
        b = blood_lines[i] if i < len(blood_lines) else "<EOF>"
        if c != b:
            diffs.append((i + 1, c, b))
    return diffs

MOVIE_PROPS = "\n".join([
    "state _root", "bounds _root", "frame _root",
])

def movie_commands(fps: float, frames: int):
    lines = [MOVIE_PROPS]
    dt = 1.0 / fps
    for f in range(frames):
        lines.append(f"advance {dt!r}")
        lines.append("render")
        if f % 5 == 4:
            lines.append("state _root")
            lines.append("bounds _root")
            lines.append("frame _root")
    return "\n".join(lines) + "\n"

MADEUP_COMMANDS = """advance 0.001
state _root
get _root _x
get _root _width
get _root _height
set _root _x n:25.5
set _root _y n:-13.25
set _root _xscale n:150
set _root _yscale n:75
set _root _rotation n:45
set _root _alpha n:50
set _root _visible b:0
state _root
bounds _root
set _root _visible b:1
set _root _width n:640
set _root _height n:480
bounds _root
state _root
call _root createEmptyMovieClip s:holder n:92
state _root.holder
bounds _root.holder
call _root attachMovie s:mcBoundingBox s:att n:7
state _root.att
bounds _root.att
get _root.att _parent
get _root.att _name
get _root.att _target
get _root.att _totalframes
get _root.att _currentframe
set _root.att _x n:40
set _root.att _y n:30
set _root.att _rotation n:30
set _root.att _xscale n:50
set _root.att _alpha n:80
state _root.att
bounds _root.att
call _root.att duplicateMovieClip s:dup n:4
state _root.dup
bounds _root.dup
call _root.holder attachMovie s:mcBoundingBox s:inner n:2
state _root.holder.inner
bounds _root.holder.inner
call _root.holder.inner removeMovieClip
state _root.holder.inner
call _root.dup removeMovieClip
state _root.dup
render
call _root lineStyle n:2 n:16711680 n:100
call _root beginFill n:65280 n:100
call _root moveTo n:10 n:20
call _root lineTo n:110 n:120
call _root lineTo n:10 n:120
call _root endFill
bounds _root
render
call _root lineStyle
call _root moveTo n:15 n:25
call _root lineTo n:95 n:105
bounds _root
render
call _root attachMovie s:mcBoundingBox s:att2 n:8
state _root.att2
bounds _root.att2
mouse 100 200 0
call _root.att2 startDrag b:0
mouse 120 220 0
advance 0.001
state _root.att2
call _root.att2 stopDrag
mouse 200 300 0
advance 0.001
state _root.att2
mask _root.att _root.holder
maskstate _root.att
maskstate _root.holder
mask _root.att _root.att2
maskstate _root.att
maskstate _root.holder
maskstate _root.att2
frame _root
call _root stop
call _root gotoAndPlay n:5
advance 0.033333
frame _root
call _root gotoAndStop n:3
advance 0.033333
frame _root
call _root play
call _root nextFrame
advance 0.001
frame _root
gotoapply _root n:10
frame _root
state _root
render
"""

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--oracle", required=True)
    p.add_argument("--blood-bin", required=True)
    p.add_argument("--data", default=str(pathlib.Path.home() / "Games/openbf2-blood/game/pr-gaza2"))
    p.add_argument("--work", default=None)
    p.add_argument("--frames", type=int, default=20)
    args = p.parse_args()
    work = pathlib.Path(args.work) if args.work else pathlib.Path("/tmp/clips-check")
    work.mkdir(parents=True, exist_ok=True)
    movies = extract_movies(pathlib.Path(args.data), work)
    total_diffs = 0
    total_lines = 0
    total_checks = 0
    for label, path, fps in movies:
        cmds = movie_commands(fps, args.frames)
        c, b = run_pair(args.oracle, args.blood_bin, path, cmds, work, "movie_" + path.stem)
        d = compare(c, b)
        total_diffs += len(d); total_lines += max(len(c), len(b)); total_checks += 1
        print(f"movie {label:42s} frames={args.frames:2d} lines={max(len(c),len(b)):5d} -> {'MATCH' if not d else f'DIFF({len(d)})'}")
        for ln, cl, bl in d[:5]:
            print(f"  line {ln}:\n    C++  : {cl}\n    Blood: {bl}")
    # Made-up calls on the movie with exported sprite symbols.
    target = next((m for m in movies if m[0].endswith("endOfRound.swf")), movies[0])
    c, b = run_pair(args.oracle, args.blood_bin, target[1], MADEUP_COMMANDS, work, "madeup")
    d = compare(c, b)
    total_diffs += len(d); total_lines += max(len(c), len(b)); total_checks += 1
    print(f"made-up calls on {target[0]:35s} lines={max(len(c),len(b)):5d} -> {'MATCH' if not d else f'DIFF({len(d)})'}")
    for ln, cl, bl in d[:20]:
        print(f"  line {ln}:\n    C++  : {cl}\n    Blood: {bl}")
    print(f"\nTOTAL: {total_checks} checks, {total_lines} lines compared, {total_diffs} differences")
    sys.exit(0 if total_diffs == 0 else 1)

if __name__ == "__main__":
    main()
