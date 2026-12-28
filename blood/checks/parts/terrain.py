"""Ground height: terrain.height in Blood against HeightmapCluster::getHeightInWorldCoords in C++, on gaza_2.

Cases are a fixed set of points that lands on tile and cell borders, and, when a recording exists, the
points a running C++ client really asked about, held against the answers it really gave.
"""
import random
import struct
import zipfile

import common
from parts import tests

NAME = "terrain"
# The Linux client's own flags (CMakeLists.txt, RelWithDebInfo), so the C++ timings are the game's.
FLAGS = ["-std=gnu++14", "-O2", "-w", "-fno-access-control", "-fno-strict-aliasing", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-ffp-contract=off", "-fno-omit-frame-pointer", "-fno-devirtualize",
         "-fno-devirtualize-speculatively", "-ffunction-sections", "-fdata-sections", "-DDEDICATED=0",
         "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1",
         "-DBF2_NATIVE_X87=1", "-D_ITERATOR_DEBUG_LEVEL=0"]
ENGINE = common.REPO / "Code/BF2"
DAMAGE = ("pkg/terrain/terrain.blood", "(blend + base) * t.meta.scale_y", "(base + blend * 0.999) * t.meta.scale_y")
# The part's own tests look at roads and tiles, which the height damage does not touch.
ROAD_DAMAGE = ("pkg/terrain/terrain.blood", "version_minor: minor,", "version_minor: major,")


def fixed_points():
    """Every border of the nine tiles and points a little either side of it, then seeded random ones."""
    points = []
    borders = [-1536.0, -1024.0, -512.0, -2.0, 0.0, 2.0, 512.0, 1024.0, 1536.0]
    offsets = [-0.5, -0.0001, 0.0, 0.0001, 0.5]
    for x in borders:
        for z in borders:
            points += [(x + ox, z + oz) for ox in offsets for oz in offsets]
    r = random.Random(1150)
    while len(points) < 100_000:
        points.append((r.uniform(-1540.0, 1540.0), r.uniform(-1540.0, 1540.0)))
    return b"".join(struct.pack("<ff", x, z) for x, z in points)


def unpack(ctx):
    out = ctx.work / "terrain" / "data"
    (out / "roads").mkdir(parents=True, exist_ok=True)
    level = ctx.data / "mods/pr/levels/gaza_2"
    for archive in ("server.zip", "client.zip"):
        with zipfile.ZipFile(level / archive) as z:
            for name in z.namelist():
                lower = name.lower()
                if lower.startswith("heightmap") and lower.endswith((".raw", ".mat")) or lower == "roads/m1_compiled.mesh":
                    (out / lower).write_bytes(z.read(name))
    return out


def oracle(ctx):
    program = ctx.work / "terrain" / "heights"
    if not program.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/heights.cpp", ENGINE / "Physics/Heightmap.cpp",
                         ENGINE / "Physics/HeightmapCluster.cpp", ENGINE / "Math/Vec3.cpp"],
                        [*FLAGS, f"-include{ENGINE}/Core/BuildConfig.h", f"-include{ENGINE}/Core/PlatformCompat.h"],
                        program, includes=[ENGINE], link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"])
    return program


def blood_program(ctx, damaged):
    name = "terrain-damaged" if damaged else "terrain"
    program = ctx.work / "terrain" / name
    if not program.exists():
        ws = ctx.workspace(name, mutations=[DAMAGE] if damaged else [], programs=["check_heights"])
        ctx.blood_build(ws, "check_heights.main", program)
    return program


def heights(ctx, program, data, points, label, repeat):
    out = ctx.work / "terrain" / f"{label}.out"
    printed = ctx.run([program, data, points, out, repeat]).stdout.split()
    values = out.read_bytes()
    if len(values) != int(printed[0]) * 4 or not values:
        raise common.Failed(f"{label}: {len(values) // 4} answers for {printed[0]} points")
    return values, float(printed[1])


def unequal(a, b):
    if len(a) != len(b):
        raise common.Failed("the two sides answered a different number of points")
    return sum(a[i:i + 4] != b[i:i + 4] for i in range(0, len(a), 4))


def check(ctx, damaged):
    data = unpack(ctx)
    engine, port = oracle(ctx), blood_program(ctx, damaged)
    points = ctx.work / "terrain" / "fixed.points"
    points.write_bytes(fixed_points())
    tag = "damaged" if damaged else "clean"
    cpp, cpp_ns = heights(ctx, engine, data, points, f"cpp-{tag}", 20)
    blood, blood_ns = heights(ctx, port, data, points, f"blood-{tag}", 20)
    rows = [common.Row(NAME, "functions", len(cpp) // 4, unequal(cpp, blood), cpp_ns, blood_ns,
                       "height at fixed points over all nine gaza_2 maps, C++ built from the engine's own two files")]

    recorded = ctx.recordings / "heights.bin"
    if recorded.exists():
        raw = recorded.read_bytes()
        asked = ctx.work / "terrain" / "recorded.points"
        asked.write_bytes(b"".join(raw[i:i + 8] for i in range(0, len(raw), 12)))
        game = b"".join(raw[i + 8:i + 12] for i in range(0, len(raw), 12))
        blood, blood_ns = heights(ctx, port, data, asked, f"blood-recorded-{tag}", 50)
        rows.append(common.Row(NAME, "functions, recorded", len(game) // 4, unequal(game, blood), None, blood_ns,
                               "points a running C++ client asked about on gaza_2, against the answers it gave"))
    else:
        rows.append(common.Row(NAME, "functions, recorded",
                               note="no recording of a running game; run with --live, or pass --recordings"))
    rows.append(tests.run(ctx, NAME, "pkg/terrain", ROAD_DAMAGE if damaged else None,
                          "the part's own tests of tiles, roads and damaged files", data=True,
                          extra={"BF2_TERRAIN_DATA": str(data)}))
    return rows
