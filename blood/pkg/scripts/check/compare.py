#!/usr/bin/env python3
"""Compare what blood/pkg/scripts reads from a level with what the engine's own C++ console reads.

    BF2_BLOOD_DATA=<game folder> python3 -I blood/pkg/scripts/check/compare.py <work dir> [level mode size]

The game folder is the one holding mods/pr; <work dir> is outside the repository and receives the
extracted scripts, both binaries and both readers' output. Level defaults to gaza_2 gpm_coop 16.
Needs `blood` on PATH and g++. Exits 1 when any command or placement differs.
"""
import importlib.util
import os
import pathlib
import shutil
import subprocess
import sys
import zipfile

CHECK = pathlib.Path(__file__).resolve().parent
ROOT = CHECK.parents[3]
ENGINE = ROOT / "Code" / "BF2"


def run(*command, **options):
    subprocess.run([str(part) for part in command], check=True, **options)


def build(work):
    run("blood", "build", "scripts_check.main", "-o", work / "blood-reader", cwd=ROOT / "blood")
    run("g++", "-std=c++17", "-fpermissive", "-w", "-ffunction-sections", "-fdata-sections",
        "-DDEDICATED=1", "-include", ENGINE / "Core" / "BuildConfig.h",
        CHECK / "harness.cpp", ENGINE / "IO" / "Console" / "Console.cpp",
        ENGINE / "Core" / "StringUtil.cpp", ENGINE / "Math" / "Vec3.cpp",
        "-Wl,--gc-sections", "-o", work / "engine-reader")


def commands(path, encoding):
    """One command per line. The engine resolves `..` and ignores case in a script's directory."""
    lines = []
    for line in path.read_bytes().decode(encoding).split("\n"):
        if not line:
            continue
        name, directory, *arguments = line.split("\t")
        lines.append((name, directory.rstrip("/").lower(), *arguments))
    return lines


def placements(path, encoding):
    return [tuple(line.split("\t")) for line in path.read_bytes().decode(encoding).split("\n") if line]


def first_difference(label, engine, blood):
    for index, (left, right) in enumerate(zip(engine, blood)):
        if left != right:
            print(f"DIFFER {label} #{index}\n  engine: {left}\n  blood:  {right}")
            return False
    if len(engine) != len(blood):
        print(f"DIFFER {label}: engine has {len(engine)}, blood has {len(blood)}")
        return False
    print(f"equal  {label}: {len(engine)}")
    return True


def meshes_exist(mod, level, placed):
    """The engine harness builds no geometry, so mesh paths are held to the archives' own names."""
    spec = importlib.util.spec_from_file_location("extract", CHECK / "extract.py")
    extract = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(extract)
    names = set()
    for path, prefix in extract.archives(str(mod), level):
        if os.path.exists(path):
            with zipfile.ZipFile(path) as archive:
                names.update(f"{prefix}/{name}".lower().replace("\\", "/") for name in archive.namelist())
    meshes = [row[9] for row in placed if row[0] == "static" and row[9]]
    missing = sorted({mesh for mesh in meshes if mesh not in names})
    if missing:
        print(f"DIFFER meshes: {len(missing)} paths are in no mounted archive, first {missing[0]}")
        return False
    print(f"found  meshes: {len(meshes)} static objects have one, {len(set(meshes))} distinct files")
    return True


def main():
    data = os.environ.get("BF2_BLOOD_DATA")
    if len(sys.argv) not in (2, 5) or not data:
        sys.exit(__doc__)
    mod, work = pathlib.Path(data).resolve() / "mods" / "pr", pathlib.Path(sys.argv[1]).resolve()
    level, mode, size = sys.argv[2:5] if len(sys.argv) == 5 else ("gaza_2", "gpm_coop", "16")
    if work.is_relative_to(ROOT):
        sys.exit("the work directory holds game files; keep it outside the repository")
    files, engine_out, blood_out = work / "scripts", work / "engine", work / "blood"
    for stale in (files, engine_out, blood_out):
        shutil.rmtree(stale, ignore_errors=True)
    for directory in (files, engine_out, blood_out):
        directory.mkdir(parents=True)
    run(sys.executable, "-I", CHECK / "extract.py", mod, level, files)
    build(work)
    run(work / "engine-reader", files, level, mode, size, engine_out, stderr=subprocess.DEVNULL)
    run(work / "blood-reader", files, level, mode, size, blood_out)

    engine_placed = placements(engine_out / "placements.tsv", "latin-1")
    blood_placed = placements(blood_out / "placements.tsv", "utf-8")
    static = [row for row in blood_placed if row[0] == "static"]
    print(f"{level} {mode} {size}: {len(static)} static objects from "
          f"{len({row[1].lower() for row in static})} templates")
    results = [
        first_difference("commands", commands(engine_out / "trace.tsv", "latin-1"),
                         commands(blood_out / "trace.tsv", "utf-8")),
        first_difference("placements", engine_placed, [row[:9] for row in blood_placed]),
        meshes_exist(mod, level, blood_placed),
    ]
    sys.exit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
