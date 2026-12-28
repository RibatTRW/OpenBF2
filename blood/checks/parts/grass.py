"""Ground plants: UndergrowthSystem::buildPatch in Blood against the engine's own classes, on gaza_2 and asad_khal.

Twenty cells on gaza_2 and five on asad_khal are chosen from the density map so that each holds plants.
The two sides write the same bytes: for every cell a header, the 16-byte patch vertices, then the
16-bit indices. A difference is a cell whose bytes differ.
"""
import math
import pathlib
import struct
import zipfile

import common
from parts import tests

NAME = "grass"
DAMAGE = ("pkg/scene/undergrowth.blood", "(kind.size_hi - kind.size_lo) * ((random >> 16) & 0x3F).to_f32() * 0.015625",
          "(kind.size_hi - kind.size_lo) * ((random >> 16) & 0x3F).to_f32() * 0.0157")
TEST_DAMAGE = ("pkg/scene/undergrowth.blood", "ug_trunc(size * kind.size_y * 85.0)", "ug_trunc(size * kind.size_y * 86.0)")
FLAGS = ["-std=gnu++14", "-O2", "-w", "-fno-access-control", "-fno-strict-aliasing", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-ffp-contract=off", "-fno-omit-frame-pointer", "-fno-devirtualize",
         "-fno-devirtualize-speculatively", "-ffunction-sections", "-fdata-sections", "-DDEDICATED=0",
         "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1",
         "-DBF2_IMAGE_RENDDX9=1", "-D_ITERATOR_DEBUG_LEVEL=0"]
ENGINE = common.REPO / "Code/BF2"


def material_ids(dat):
    version, count = struct.unpack_from("<II", dat, 0)
    at, ids = 8, set()

    def string(o):
        n = struct.unpack_from("<i", dat, o)[0]
        return o + 4 + max(n, 0)

    for _ in range(count):
        at = string(at)
        material_id = struct.unpack_from("<i", dat, at)[0]
        ids.add(material_id)
        types = struct.unpack_from("<I", dat, at + 8)[0]
        at += 12
        for _ in range(types):
            for _ in range(3):
                at = string(at)
            at += 36 + (4 if version >= 2 else 0) + 1
            n = struct.unpack_from("<I", dat, at)[0]
            at += 4 + n * 24
            n = struct.unpack_from("<I", dat, at)[0]
            at += 4 + n * 2
            n = struct.unpack_from("<I", dat, at)[0]
            at += 4 + n * 4
    return ids


def pick_cells(density, ids, count):
    side = 513
    cells = 60
    cs = 128.0 * 2.0 / 15.0
    good = []
    for index in range(cells * cells):
        row, col = divmod(index, cells)
        min_x = (col - cells // 2) * cs
        min_z = (row - cells // 2) * cs
        x0 = int(math.floor(min_x * 0.5)) + 256
        z0 = int(math.floor(min_z * 0.5)) + 256
        x1 = int(math.floor((cs + min_x) * 0.5)) + 256
        z1 = int(math.floor((cs + min_z) * 0.5)) + 256
        x0 = 0 if x0 > side or x0 < 0 else x0
        z0 = 0 if z0 > side or z0 < 0 else z0
        x1 = 0 if x1 > side or x1 < 0 else x1
        z1 = 0 if z1 > side or z1 < 0 else z1
        hits = sum(density[z * side + x] in ids for z in range(z0, z1 + 1) for x in range(x0, x1 + 1))
        if hits >= 50:
            good.append(index)
    step = max(1, len(good) // count)
    picks = good[::step][:count]
    return picks if len(picks) == count else good[:count]


def unpack_level(ctx, name):
    out = ctx.work / "grass" / name
    out.mkdir(parents=True, exist_ok=True)
    level = ctx.data / "mods/pr/levels" / name
    with zipfile.ZipFile(level / "client.zip") as z:
        for entry in z.namelist():
            if entry.lower() in ("undergrowth.cfg", "undergrowth.dat", "undergrowth.raw"):
                (out / entry.lower()).write_bytes(z.read(entry))
    with zipfile.ZipFile(level / "server.zip") as z:
        for entry in z.namelist():
            lower = entry.lower()
            if lower.startswith("heightmap") and lower.endswith(".raw"):
                (out / lower).write_bytes(z.read(entry))
    return out


def oracle(ctx):
    program = ctx.work / "grass" / "undergrowth_oracle"
    if not program.exists():
        sources = [common.CHECKS / "cpp/undergrowth.cpp",
                   ENGINE / "Geom/UndergrowthSystem.cpp", ENGINE / "Geom/UndergrowthSystemLoad.cpp",
                   ENGINE / "Geom/UndergrowthSystemRender.cpp", ENGINE / "Physics/Heightmap.cpp",
                   ENGINE / "Physics/HeightmapCluster.cpp", ENGINE / "Math/Vec3.cpp", ENGINE / "Math/Mat4.cpp",
                   ENGINE / "Geom/MeshTemplate.cpp", ENGINE / "IO/Tokenizer.cpp"]
        ctx.cxx_compile(sources, [*FLAGS, f"-include{ENGINE}/Core/BuildConfig.h", f"-include{ENGINE}/Core/PlatformCompat.h"],
                        program, includes=[common.REPO / "Code", ENGINE / "Platform/Gfx/MacInclude",
                                           ENGINE / "Platform/Gfx/Include", ENGINE],
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"])
    return program


def blood_program(ctx, damaged):
    name = "grass-damaged" if damaged else "grass"
    program = ctx.work / "grass" / name
    if not program.exists():
        ws = ctx.workspace(name, mutations=[DAMAGE] if damaged else [], programs=["check_undergrowth"])
        ctx.blood_build(ws, "check_undergrowth.main", program)
    return program


def run_side(ctx, program, data, cells, out, label):
    r = ctx.run([program, data, cells, out])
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
            raise common.Failed("cut-off cell header")
        index, vertices, indices = struct.unpack_from("<III", a, at)
        size = 12 + vertices * 16 + indices * 2
        if struct.unpack_from("<III", b, at) != (index, vertices, indices) or a[at:at + size] != b[at:at + size]:
            differing += 1
        at += size
    return differing


def check(ctx, damaged):
    engine, port = oracle(ctx), blood_program(ctx, damaged)
    rows = []
    total_cells, total_vertices, diffs = 0, 0, 0
    for name, count in (("gaza_2", 20), ("asad_khal", 5)):
        data = unpack_level(ctx, name)
        density = (data / "undergrowth.raw").read_bytes()
        ids = material_ids((data / "undergrowth.dat").read_bytes())
        cells = data / "cells.txt"
        cells.write_text("\n".join(str(c) for c in pick_cells(density, ids, count)) + "\n")
        tag = "damaged" if damaged else "clean"
        out_cpp, out_blood = ctx.work / "grass" / f"{name}-{tag}-cpp.bin", ctx.work / "grass" / f"{name}-{tag}-blood.bin"
        vertices = run_side(ctx, engine, data, cells, out_cpp, f"{name} C++")
        run_side(ctx, port, data, cells, out_blood, f"{name} Blood")
        d = compare(out_cpp.read_bytes(), out_blood.read_bytes())
        rows.append(common.Row(NAME, f"plants, {name}", count, d, None, None,
                               f"{count} cells ({vertices} patch vertices) of {name}, against the engine's UndergrowthSystem"))
        total_cells += count
        total_vertices += vertices
        diffs += d
    rows.append(tests.run(ctx, NAME, "pkg/scene", TEST_DAMAGE if damaged else None,
                          "the undergrowth tests with made-up data"))
    return rows
