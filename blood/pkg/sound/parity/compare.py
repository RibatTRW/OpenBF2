#!/usr/bin/env python3
"""C++ vs Blood parity check and broken-on-purpose mutation suite for blood/pkg/sound.

Builds the C++ oracle from oracle.cpp and the Blood parity runner from sound.parity_main,
compares every single line (IEEE-754 bit patterns and tick-exact sound events) for 0 differences,
then mutates 8 distinct sound behaviours in a scratch copy and verifies every mutation is caught.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

REPO = pathlib.Path(__file__).resolve().parents[4]
PARITY_DIR = pathlib.Path(__file__).resolve().parent

MUTATIONS = [
    ("engine-sway-downshift", "pkg/sound/engine_sound.blood",
     "if old_gear > gear {\n            amp = amp * 0.5",
     "if old_gear > gear {\n            amp = amp * 0.25"),
    ("wheel-hysteresis-start", "pkg/sound/engine_sound.blood",
     "else if w.value > 0.050000001 {",
     "else if w.value > 0.15 {"),
    ("footstep-material-alias", "pkg/sound/soldier_sound.blood",
     "s.slot_template_id[i] = s.slot_template_id[0]",
     "s.slot_template_id[i] = -1"),
    ("distance-delay-speed", "pkg/sound/scheduler.blood",
     "let scaled: f32 = (distance - threshold) * factor * 0.002915452",
     "let scaled: f32 = (distance - threshold) * factor * 0.005"),
    ("obstruction-max-scale", "pkg/sound/obstruction.blood",
     "obstruction = clampf((1.0 - (a1 + a2) * 0.31830987) * cfg.obstruction_max, 0.0, 1.0)",
     "obstruction = clampf((1.0 - (a1 + a2) * 0.5) * cfg.obstruction_max, 0.0, 1.0)"),
    ("reverb-room-millibels", "pkg/sound/reverb.blood",
     "(std.f32.log10(volume) * 2000.0).to_i32()",
     "(std.f32.log10(volume) * 1000.0).to_i32()"),
    ("voice-ducking-state3", "pkg/sound/scheduler.blood",
     "m.groups[0].target = if s2 || s1 { 0.0 } else if s3 { 0.125 } else if s0 { 0.25 } else { 1.0 }",
     "m.groups[0].target = if s2 || s1 { 0.0 } else if s3 { 0.5 } else if s0 { 0.25 } else { 1.0 }"),
    ("music-fade-step", "pkg/sound/music.blood",
     "m.fade = m.fade - (0.0099999998 / m.fade_seconds)",
     "m.fade = m.fade - (0.05 / m.fade_seconds)"),
]


def run(cmd, cwd=None):
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"command failed ({r.returncode}): {cmd}\n{r.stderr}\n{r.stdout}")
    return r


def compare_lines(cpp_lines, blood_lines):
    diffs = []
    n = max(len(cpp_lines), len(blood_lines))
    for i in range(n):
        a = cpp_lines[i] if i < len(cpp_lines) else "<EOF>"
        b = blood_lines[i] if i < len(blood_lines) else "<EOF>"
        if a != b:
            diffs.append((i + 1, a, b))
    return diffs


def build_blood(blood_bin, work, name, mutation=None):
    ws = work / f"ws-{name}"
    shutil.rmtree(ws, ignore_errors=True)
    ws.mkdir(parents=True)
    shutil.copytree(REPO / "blood" / "pkg", ws / "pkg", ignore=shutil.ignore_patterns(".blood", "__pycache__"))
    shutil.copytree(REPO / "blood" / "apps", ws / "apps", ignore=shutil.ignore_patterns(".blood", "__pycache__"))
    shutil.copy(REPO / "blood" / "workspace.blood", ws / "workspace.blood")
    if mutation is not None:
        _, rel, old, new = mutation
        f = ws / rel
        txt = f.read_text()
        if txt.count(old) != 1:
            raise RuntimeError(f"mutation {mutation[0]} failed: {old!r} count={txt.count(old)}")
        f.write_text(txt.replace(old, new))
    out = ws / "parity_blood"
    run([blood_bin, "build", "sound_check.main", "-o", out], cwd=ws)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--blood", default=os.environ.get("BLOOD") or shutil.which("blood"))
    parser.add_argument("--work", help="scratch folder outside repo")
    args = parser.parse_args()
    if not args.blood:
        sys.exit("compare.py: set --blood or BLOOD")
    keep = args.work is not None
    work = pathlib.Path(args.work or tempfile.mkdtemp(prefix="sound-parity-")).resolve()
    work.mkdir(parents=True, exist_ok=True)
    try:
        cpp_bin = work / "oracle_cpp"
        run(["g++", "-O2", "-std=c++17", "-DDEDICATED=0", f"-I{REPO}", PARITY_DIR / "oracle.cpp", "-lm", "-o", cpp_bin])

        t0 = time.monotonic()
        cpp_out = run([cpp_bin]).stdout.strip().splitlines()
        cpp_ms = (time.monotonic() - t0) * 1000.0

        blood_bin = build_blood(args.blood, work, "clean")
        t1 = time.monotonic()
        blood_out = run([blood_bin, "--parity"]).stdout.strip().splitlines()
        blood_ms = (time.monotonic() - t1) * 1000.0

        diffs = compare_lines(cpp_out, blood_out)
        print(f"clean: {len(cpp_out)} lines compared, {len(diffs)} differences (C++ {cpp_ms:.2f} ms, Blood {blood_ms:.2f} ms)")
        if diffs:
            for ln, a, b in diffs[:10]:
                print(f"  line {ln}:\n    C++  : {a}\n    Blood: {b}")
            return 1

        # Broken-on-purpose mutations
        for mut in MUTATIONS:
            mbin = build_blood(args.blood, work, f"mut-{mut[0]}", mutation=mut)
            mout = run([mbin, "--parity"]).stdout.strip().splitlines()
            mdiffs = compare_lines(cpp_out, mout)
            print(f"mutation {mut[0]}: {len(mdiffs)} differences")
            if len(mdiffs) == 0:
                print(f"ERROR: mutation {mut[0]} was NOT caught!")
                return 1
        print(f"ALL {len(MUTATIONS)} mutations caught; 0 clean differences.")
        return 0
    finally:
        if not keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
