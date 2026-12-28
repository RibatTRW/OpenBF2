"""Overgrowth: OverGrowth::preLoadResources and addStaticObjects in Blood against the engine's own classes, on gaza_2 and asad_khal.

Twenty patches on gaza_2 and five on asad_khal are chosen from the level's static overgrowth objects so that each holds instances.
The two sides write the same bytes: for every patch a header, then each instance's 32-byte geometry name, 16-float world matrix, scale, shadow and flags. A difference is a patch whose bytes differ.
"""
import pathlib
import struct
import zipfile

import common
from parts import tests

NAME = "overgrowth"
DAMAGE = ("pkg/scene/overgrowth.blood", "og_world_matrix(obj.x, obj.y, obj.z, obj.yaw, obj.pitch, obj.roll)",
          "og_world_matrix(obj.x + 0.5, obj.y, obj.z, obj.yaw, obj.pitch, obj.roll)")
TEST_DAMAGE = ("pkg/scene/overgrowth.blood", "assert bytes[0] == 3 && bytes[4] == 1 && bytes[8] == 2",
               "assert bytes[0] == 3 && bytes[4] == 1 && bytes[8] == 3")
FLAGS = ["-std=gnu++14", "-O2", "-w", "-fno-access-control", "-fno-strict-aliasing", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-ffp-contract=off", "-fno-omit-frame-pointer", "-fno-devirtualize",
         "-fno-devirtualize-speculatively", "-ffunction-sections", "-fdata-sections", "-DDEDICATED=0",
         "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1",
         "-DBF2_IMAGE_RENDDX9=1", "-D_ITERATOR_DEBUG_LEVEL=0"]
ENGINE = common.REPO / "Code/BF2"


def read_objects(text):
    objs, cur = [], None
    for raw in text.replace("\r", "\n").split("\n"):
        line = raw.strip()
        if not line:
            continue
        words = line.split()
        if words[0] == "Object.create" and len(words) >= 2:
            if cur is not None and cur[5]:
                objs.append(cur)
            cur = [words[1], 0.0, 0.0, 0.0, (0.0, 0.0, 0.0), False]
        elif cur is not None and words[0].lower() == "object.absoluteposition" and len(words) >= 2:
            v = [float(x) for x in words[1].split("/")[:3]]
            while len(v) < 3:
                v.append(0.0)
            cur[1], cur[2], cur[3] = v[0], v[1], v[2]
        elif cur is not None and words[0].lower() == "object.rotation" and len(words) >= 2:
            v = [float(x) for x in words[1].split("/")[:3]]
            while len(v) < 3:
                v.append(0.0)
            cur[4] = (v[0], v[1], v[2])
        elif cur is not None and words[0].lower() == "object.isovergrowth" and len(words) >= 2:
            cur[5] = words[1] not in ("0", "false")
    if cur is not None and cur[5]:
        objs.append(cur)
    return objs


def view_distance(con_text):
    for raw in con_text.splitlines():
        words = raw.strip().split()
        if len(words) >= 2 and words[0].lower() == "overgrowth.viewdistance":
            return float(words[1])
    return 500.0


def pick_cells(objs, con_text, count):
    cell_base = view_distance(con_text) / 4.0
    extent = 1026.0
    cells = int(extent / cell_base)
    cell_size = extent / cells
    patch_count = int((extent * (1.0 / cell_size) + 1.0) * 0.5) * 2
    seen = []
    for obj in objs:
        px = int((obj[1] + extent * 0.5) / cell_size)
        pz = int((obj[3] + extent * 0.5) / cell_size)
        if 0 <= px < patch_count and 0 <= pz < patch_count:
            idx = pz * patch_count + px
            if idx not in seen:
                seen.append(idx)
    if len(seen) < count:
        raise common.Failed(f"only {len(seen)} patches hold static overgrowth objects")
    return seen[:count]


def unpack_level(ctx, name):
    out = ctx.work / "overgrowth" / name
    (out / "overgrowth").mkdir(parents=True, exist_ok=True)
    level = ctx.data / "mods/pr/levels" / name
    with zipfile.ZipFile(level / "server.zip") as z:
        for entry in z.namelist():
            lower = entry.lower()
            if lower in ("overgrowth/overgrowth.con", "overgrowth/overgrowth.raw",
                         "overgrowth/overgrowthshadowmap.raw", "staticobjects.con") \
                    or (lower.startswith("heightmap") and lower.endswith(".raw")):
                target = out / lower
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(z.read(entry))
    text = (out / "staticobjects.con").read_text(errors="replace")
    objs = read_objects(text)
    with open(out / "objects.txt", "w") as f:
        for obj in objs:
            yaw, pitch, roll = obj[4]
            f.write(f"{obj[0]} {obj[1]} {obj[2]} {obj[3]} {yaw} {pitch} {roll}\n")
    con_text = (out / "overgrowth/overgrowth.con").read_text(errors="replace")
    cells = out / "cells.txt"
    cells.write_text("\n".join(str(c) for c in pick_cells(objs, con_text, 20 if name == "gaza_2" else 5)) + "\n")
    return out


def oracle(ctx):
    program = ctx.work / "overgrowth" / "overgrowth_oracle"
    if not program.exists():
        sources = [common.CHECKS / "cpp/overgrowth.cpp",
                   ENGINE / "Geom/Overgrowth/OverGrowth.cpp", ENGINE / "Geom/Overgrowth/OverGrowthCells.cpp",
                   ENGINE / "Geom/Overgrowth/OverGrowthLoad.cpp", ENGINE / "Physics/Heightmap.cpp",
                   ENGINE / "Physics/HeightmapCluster.cpp", ENGINE / "Math/Vec3.cpp", ENGINE / "Math/Mat4.cpp",
                   ENGINE / "Geom/MeshTemplate.cpp", ENGINE / "IO/Tokenizer.cpp"]
        ctx.cxx_compile(sources, [*FLAGS, f"-include{ENGINE}/Core/BuildConfig.h", f"-include{ENGINE}/Core/PlatformCompat.h"],
                        program, includes=[common.REPO / "Code", ENGINE / "Platform/Gfx/MacInclude",
                                           ENGINE / "Platform/Gfx/Include", ENGINE],
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"])
    return program


def blood_program(ctx, damaged):
    name = "overgrowth-damaged" if damaged else "overgrowth"
    program = ctx.work / "overgrowth" / name
    if not program.exists():
        ws = ctx.workspace(name, mutations=[DAMAGE] if damaged else [], programs=["check_overgrowth"])
        ctx.blood_build(ws, "check_overgrowth.main", program)
    return program


def run_side(ctx, program, data, cells, out, label, extra=()):
    r = ctx.run([program, data, *extra, cells, out])
    lines = r.stdout.strip().splitlines()
    total = lines[-1].split() if lines else []
    if not total or total[0] != "TOTAL":
        raise common.Failed(f"{label}: no TOTAL line")
    return int(total[2].split("=")[1]) if len(total) > 2 else 0


def compare(a, b):
    if len(a) != len(b):
        raise common.Failed("the two sides wrote a different number of bytes")
    if not a:
        return 0
    at, differing = 0, 0
    while at < len(a):
        if at + 12 > len(a):
            raise common.Failed("cut-off patch header")
        index, x, count = struct.unpack_from("<III", a, at)
        size = 12 + count * 108
        if struct.unpack_from("<III", b, at) != (index, x, count) or a[at:at + size] != b[at:at + size]:
            differing += 1
        at += size
    return differing


def check(ctx, damaged):
    engine, port = oracle(ctx), blood_program(ctx, damaged)
    rows = []
    total_instances, diffs = 0, 0
    for name, count in (("gaza_2", 20), ("asad_khal", 5)):
        data = unpack_level(ctx, name)
        cells = data / "cells.txt"
        tag = "damaged" if damaged else "clean"
        out_cpp, out_blood = ctx.work / "overgrowth" / f"{name}-{tag}-cpp.bin", ctx.work / "overgrowth" / f"{name}-{tag}-blood.bin"
        instances = run_side(ctx, engine, data, cells, out_cpp, f"{name} C++", (data / "objects.txt",))
        run_side(ctx, port, data, cells, out_blood, f"{name} Blood")
        d = compare(out_cpp.read_bytes(), out_blood.read_bytes())
        rows.append(common.Row(NAME, f"static overgrowth, {name}", count, d, None, None,
                               f"{count} patches ({instances} instances) of {name}, against the engine's OverGrowth"))
        total_instances += instances
        diffs += d
    rows.append(tests.run(ctx, NAME, "pkg/scene", TEST_DAMAGE if damaged else None,
                          "the overgrowth tests with made-up data"))
    return rows
