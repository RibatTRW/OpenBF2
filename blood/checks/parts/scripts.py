"""The level and object scripts: every command and placement the engine's own console reads from them.

The C++ side is the real IO/Console/Console.cpp, built with blood/pkg/scripts/check/harness.cpp.
"""
import importlib.util
import itertools
import os
import sys
import time
import zipfile

import common

NAME = "scripts"
DAMAGE = ("pkg/scripts/world.blood", "p.rotation = parse_vec3(value)", "p.position = parse_vec3(value)")
CHECK = common.REPO / "blood/pkg/scripts/check"
LEVEL = ("gaza_2", "gpm_coop", "16")


def load(path):
    spec = importlib.util.spec_from_file_location(f"scripts_{path.stem}", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def differing(left, right):
    return sum(a != b for a, b in itertools.zip_longest(left, right))


def check(ctx, damaged):
    theirs = load(CHECK / "compare.py")
    mod = ctx.data / "mods/pr"
    files = ctx.work / "scripts-files"
    engine = ctx.work / "scripts-engine"
    if not files.exists():
        ctx.run([sys.executable, "-I", CHECK / "extract.py", mod, LEVEL[0], files])
    reader = engine / "engine-reader"
    if not reader.exists():
        engine.mkdir(parents=True, exist_ok=True)
        sources = [CHECK / "harness.cpp"] + [theirs.ENGINE / p for p in
                                             ("IO/Console/Console.cpp", "Core/StringUtil.cpp", "Math/Vec3.cpp")]
        ctx.cxx_compile(sources, ["-std=c++17", "-O2", "-fpermissive", "-w", "-ffunction-sections",
                                  "-fdata-sections", "-DDEDICATED=1", "-include",
                                  str(theirs.ENGINE / "Core/BuildConfig.h")], reader, link=["-Wl,--gc-sections"])
    ws = ctx.workspace("scripts-damaged" if damaged else "scripts", mutations=[DAMAGE] if damaged else [])
    blood = ws / "blood-reader"
    ctx.blood_build(ws, "scripts_check.main", blood)

    seconds = {}
    for side, program in (("engine", reader), ("blood", blood)):
        out = ctx.work / ("scripts-damaged" if damaged else "scripts-out") / side
        out.mkdir(parents=True, exist_ok=True)
        started = time.monotonic()
        ctx.run([program, files, *LEVEL, out])
        seconds[side] = (time.monotonic() - started, out)

    encodings = {"engine": "latin-1", "blood": "utf-8"}
    commands = {side: theirs.commands(out / "trace.tsv", encodings[side]) for side, (_, out) in seconds.items()}
    placed = {side: theirs.placements(out / "placements.tsv", encodings[side]) for side, (_, out) in seconds.items()}
    cases = len(commands["engine"]) + len(placed["engine"])
    differences = (differing(commands["engine"], commands["blood"]) +
                   differing(placed["engine"], [row[:9] for row in placed["blood"]]))
    # The engine harness builds no geometry, so each mesh path is held to the archives' own names.
    extract = load(CHECK / "extract.py")
    names = set()
    for archive, prefix in extract.archives(str(mod), LEVEL[0]):
        if os.path.exists(archive):
            with zipfile.ZipFile(archive) as z:
                names.update(f"{prefix}/{n}".lower().replace("\\", "/") for n in z.namelist())
    meshes = {row[9] for row in placed["blood"] if row[0] == "static" and row[9]}
    absent = meshes - names
    cases += len(meshes)
    differences += len(absent)

    note = f"{LEVEL[0]} {LEVEL[1]} {LEVEL[2]}: {len(commands['engine'])} commands, {len(placed['engine'])} placements"
    note += f", {len(meshes)} mesh paths checked against the archives; per case is the whole load divided by commands"
    return [common.Row(NAME, "level load", cases, differences,
                       seconds["engine"][0] * 1e9 / len(commands["engine"]),
                       seconds["blood"][0] * 1e9 / len(commands["engine"]), note)]
