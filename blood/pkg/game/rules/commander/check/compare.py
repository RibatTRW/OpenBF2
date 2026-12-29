#!/usr/bin/env python3
"""Compares blood/pkg/game/rules/commander with the real C++ client classes compiled from
Code/BF2 (Trigger, TriggerManager, AmbientEffectArea, CommanderToolsManager, Random) on made-up
inputs, then checks that broken-on-purpose copies of the Blood module are caught.

Usage: python3 blood/pkg/game/rules/commander/check/compare.py [--blood <blood>] [--work <dir>] [--skip-mutations]
Needs g++, python3 and Blood; no game files.
"""
import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[5]
BF = REPO / "Code/BF2"
ORACLE = HERE / "oracle.cpp"
CPP_SOURCES = [
    "Game/Objects/Game/Trigger.cpp",
    "Game/Objects/Game/TriggerManager.cpp",
    "Game/Objects/Game/AmbientEffectArea.cpp",
    "Game/Objects/Game/CommanderToolsManager.cpp",
    "Game/GameLogic/Player.cpp",
    "Core/Random.cpp",
    "Game/Objects/Fx/ParticleTemplate.cpp",
]
SKIP_PREFIX = (
    "_ZSt", "_ZNSt", "_ZNKSt", "_ZdlPv", "_Znwm", "_Zda", "__cxa", "__gxx", "_Unwind",
    "_GLOBAL_OFFSET_TABLE_", "__dso_handle", "__stack_chk", "memcpy", "memset", "strlen",
    "memcmp", "memmove", "strcmp", "strtol", "atoi", "abort", "acos", "asin", "atan", "cos",
    "sin", "tan", "log", "sqrt", "pow", "floor", "ceil", "fabs", "__assert", "__errno",
    "stdout", "stderr", "operator", "_ITM", "__gmon", "__tls", "_ZTVN10", "__ctype",
    "printf", "setvbuf", "puts", "putchar", "fwrite", "fflush",
)

# One broken copy per Blood function the scenario reaches. Each must make the comparison differ.
MUTATIONS = [
    ("special-guid", "pkg/game/rules/commander/state.blood",
     "if reduced < 0 { r } else { reduced.to_u32() }",
     "if reduced < 0 { r + 1 } else { reduced.to_u32() }"),
    ("clamp-chance", "pkg/game/rules/commander/state.blood",
     "if chance < 0.0 { 0.0 } else if chance > 1.0 { 1.0 } else { chance }",
     "if chance < 0.0 { 0.5 } else if chance > 1.0 { 1.0 } else { chance }"),
    ("in-area-boundary", "pkg/game/rules/commander/trigger.blood",
     "radius > std.f32.sqrt(", "radius >= std.f32.sqrt("),
    ("random-trigger-seed", "pkg/game/rules/commander/trigger.blood",
     "+ 3793797", "+ 3793798"),
    ("handle-trigger-elapsed", "pkg/game/rules/commander/trigger.blood",
     "let elapsed = (ticks.to_f32().to_f64() * s.clock.time).to_f32()",
     "let elapsed = (ticks.to_f32().to_f64() * s.clock.time * 0.5).to_f32()"),
    ("execute-trigger-stamp", "pkg/game/rules/commander/trigger.blood",
     "s.triggers[at].last_trigger_tick = s.clock.tick.to_i32()",
     "s.triggers[at].last_trigger_tick = s.clock.tick.to_i32() + 1"),
    ("update-on-time-stamp", "pkg/game/rules/commander/trigger.blood",
     "s.triggers[at].last_test_tick = s.clock.tick.to_i32()\n}",
     "s.triggers[at].last_test_tick = s.clock.tick.to_i32() - 1\n}"),
    ("update-on-event-gate", "pkg/game/rules/commander/trigger.blood",
     "pub fn update_on_event(mut s: State, at: u64, kind: TriggerEvent, source: Source, position: game.Vec3) {\n    if s.triggers[at].template.minimum_time_between_triggering > since_triggered(s, at) { return }",
     "pub fn update_on_event(mut s: State, at: u64, kind: TriggerEvent, source: Source, position: game.Vec3) {\n    if s.triggers[at].template.minimum_time_between_triggering < since_triggered(s, at) { return }"),
    ("event-null-gate", "pkg/game/rules/commander/trigger.blood",
     "    if source is .Nobody { return }\n    match kind {",
     "    match kind {"),
    ("scan-cursor-after-add", "pkg/game/rules/commander/trigger.blood",
     "    let at_end = s.next >= s.triggers.len()",
     "    let at_end = false"),
    ("commander-camera-visible", "pkg/game/rules/commander/camera.blood",
     "    if !top_down_view(s, is_commander) { return false }",
     "    if !top_down_view(s, is_commander) { return true }"),
    ("remove-trigger", "pkg/game/rules/commander/trigger.blood",
     "if s.triggers[i].id != id { kept.push(copy_trigger(s.triggers[i])) }",
     "if s.triggers[i].id != id && i != 2 { kept.push(copy_trigger(s.triggers[i])) }"),
    ("ambient-next-id", "pkg/game/rules/commander/ambient.blood",
     "let id = s.next_area\n    s.next_area += 1",
     "let id = s.next_area\n    s.next_area += 2"),
    ("ambient-remove-all", "pkg/game/rules/commander/ambient.blood",
     "s.areas.clear(); s.next_area = 0", "s.areas.clear(); s.next_area = 1"),
    ("ambient-unit-random", "pkg/game/rules/commander/ambient.blood",
     "v.to_f64() * 0.000000059604644775390625",
     "v.to_f64() * 0.000000059604644775390625 * 1.01"),
    ("ambient-normal-draw", "pkg/game/rules/commander/ambient.blood",
     "let first_unit = first_raw.to_f32() * 0.000000059604645",
     "let first_unit = first_raw.to_f32() * 0.000000029802322"),
    ("tool-state-update", "pkg/game/rules/commander/tools.blood",
     "s.tools.teams[t].uav_active_time -= dt", "s.tools.teams[t].uav_active_time -= dt * 0.5"),
    ("uav-ready", "pkg/game/rules/commander/tools.blood",
     "t.uav_reload_time <= 0.0", "t.uav_reload_time < 0.0 || t.uav_reload_time <= 0.0 && false"),
    ("uav-active-position", "pkg/game/rules/commander/tools.blood",
     "if !(t.uav_active_time > 0.0) { return .None }\n    .Some(t.uav_position)",
     "if !(t.uav_active_time > 0.0) { return .None }\n    .Some(game.Vec3 { x: t.uav_position.x + 1.0, y: t.uav_position.y, z: t.uav_position.z })"),
    ("drop-deviation-angle", "pkg/game/rules/commander/tools.blood",
     "let angle = degrees.to_f64() / 360.0 * 6.28",
     "let angle = degrees.to_f64() / 360.0 * 6.283185307179586"),
]


def run(cmd, **kw):
    subprocess.run(cmd, check=True, **kw)


def compile_oracle(out_dir: pathlib.Path) -> pathlib.Path:
    out_dir.mkdir(parents=True, exist_ok=True)
    cxx = [
        "g++", "-std=c++17", "-O1", "-fpermissive", "-w", "-ffunction-sections", "-fdata-sections",
        "-DDEDICATED=0", "-D__fastcall=", "-D__int64=long long", "-D_stricmp=strcasecmp",
        "-include", str(BF / "Core/BuildConfig.h"), "-I", str(BF),
    ]
    objs = []
    for rel in CPP_SOURCES + [str(ORACLE)]:
        src = pathlib.Path(rel) if not os.path.isabs(rel) else pathlib.Path(rel)
        if not src.is_absolute():
            src = BF / src
        obj = out_dir / (src.stem + ".o")
        run(cxx + ["-c", str(src), "-o", str(obj)])
        objs.append(obj)
    undef = set()
    for obj in objs:
        out = subprocess.check_output(["nm", "-u", str(obj)], text=True)
        for line in out.splitlines():
            parts = line.split()
            if len(parts) == 2 and parts[0] == "U":
                undef.add(parts[1])
    defined = set()
    for obj in [objs[-1]]:
        out = subprocess.check_output(["nm", "--defined-only", str(obj)], text=True)
        for line in out.splitlines():
            parts = line.split()
            if len(parts) == 3:
                defined.add(parts[2])
    lines = [".text"]
    for sym in sorted(undef - defined):
        if any(sym.startswith(p) for p in SKIP_PREFIX):
            continue
        if sym.startswith(("_ZTVNSt", "_ZTINSt", "_ZTSNSt", "_ZTTNSt", "_ZTVSt", "_ZTISt", "_ZTSSt", "_ZTTSt")):
            continue
        if "vtable" in sym or "typeinfo" in sym or sym.startswith("_ZTIN") or sym.startswith("_ZTVN4dice"):
            lines.append(f".comm {sym},64")
        else:
            lines.append(f".weak {sym}\n.type {sym},@function\n{sym}:\n xorl %eax,%eax\n ret")
    stubs_s = out_dir / "stubs.S"
    stubs_s.write_text("\n".join(lines) + "\n")
    stubs_o = out_dir / "stubs.o"
    run(["gcc", "-c", str(stubs_s), "-o", str(stubs_o)])
    exe = out_dir / "oracle"
    run(["g++", "-Wl,--gc-sections"] + [str(o) for o in objs] + [str(stubs_o), "-o", str(exe), "-lm"])
    return exe


def build_blood(blood_bin: str, blood_dir: pathlib.Path, out_exe: pathlib.Path) -> pathlib.Path:
    run([blood_bin, "build", "game.rules.commander.main", "-o", str(out_exe)], cwd=str(blood_dir))
    return out_exe


def compare_rows(cpp_path: pathlib.Path, blood_path: pathlib.Path):
    c_rows = cpp_path.read_text().splitlines()
    b_rows = blood_path.read_text().splitlines()
    diffs = 0
    first = None
    for i in range(max(len(c_rows), len(b_rows))):
        if i >= len(c_rows) or i >= len(b_rows):
            diffs += 1
            if first is None:
                first = f"row {i}: length cpp={len(c_rows)} blood={len(b_rows)}"
            continue
        if c_rows[i] != b_rows[i]:
            diffs += 1
            if first is None:
                first = f"row {i}: cpp={c_rows[i]!r} blood={b_rows[i]!r}"
    return max(len(c_rows), len(b_rows)), diffs, first


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--blood", default=os.environ.get("BLOOD") or shutil.which("blood"))
    ap.add_argument("--work")
    ap.add_argument("--skip-mutations", action="store_true")
    args = ap.parse_args()
    if not args.blood:
        sys.exit("compare.py: set BLOOD or put blood on PATH")
    keep = args.work is not None
    work = pathlib.Path(args.work or tempfile.mkdtemp(prefix="commander-parity-")).resolve()
    work.mkdir(parents=True, exist_ok=True)
    failed = False
    try:
        oracle = compile_oracle(work / "cpp")
        cpp_tsv = work / "cpp.tsv"
        run([str(oracle)], stdout=cpp_tsv.open("w"))
        runner = build_blood(args.blood, REPO / "blood", work / "blood-runner")
        blood_tsv = work / "blood.tsv"
        run([str(runner), str(blood_tsv)])
        cases, diffs, first = compare_rows(cpp_tsv, blood_tsv)
        print(f"[CLEAN] commander: rows={cases}, diffs={diffs}")
        if diffs:
            print(f"  FIRST DIFF: {first}")
            failed = True
        if not args.skip_mutations:
            env = dict(os.environ)
            if "XDG_CACHE_HOME" not in env:
                env["XDG_CACHE_HOME"] = str(work / "cache")
            for name, rel, old, new in MUTATIONS:
                mdir = work / f"mut-{name}" / "blood"
                if mdir.exists():
                    shutil.rmtree(mdir.parent)
                mdir.mkdir(parents=True)
                shutil.copytree(REPO / "blood/pkg", mdir / "pkg")
                shutil.copy2(REPO / "blood/workspace.blood", mdir / "workspace.blood")
                target = mdir / rel
                src = target.read_text()
                if src.count(old) != 1:
                    print(f"[MUTATION] {name}: pattern count {src.count(old)}")
                    failed = True
                    continue
                target.write_text(src.replace(old, new, 1))
                mrunner = build_blood(args.blood, mdir, work / f"mut-{name}" / "runner")
                mtsv = work / f"mut-{name}" / "blood.tsv"
                proc = subprocess.run([str(mrunner), str(mtsv)], cwd=str(work / f"mut-{name}"),
                                      env=env, capture_output=True, text=True)
                if proc.returncode != 0:
                    print(f"[MUTATION] {name}: CAUGHT (runner failed at run: {proc.stderr.strip()[:120]})")
                    continue
                _, mdiffs, mfirst = compare_rows(cpp_tsv, mtsv)
                if mdiffs > 0:
                    print(f"[MUTATION] {name}: CAUGHT ({mdiffs} rows differ; {mfirst})")
                else:
                    print(f"[MUTATION] {name}: MISSED")
                    failed = True
        sys.exit(1 if failed else 0)
    finally:
        if not keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
