"""The particles of ten effects, and of settings drawn at random, against the C++ client's own particle classes.

Both sides play one script: an emitter's settings, where it is, its ground, the wind and the ticks. Every number of
every particle is compared after every tick, bit for bit: place, speed, age, turn and picture frame, and its size,
opacity and colour. The game's shaders work the last three out for sprites, flat sprites and trails, and the colour of
meshes too, so there the C++ side applies the shaders' formula to its own template's settings and the particle's own
share of life. The ten effects' settings are read from the installed game.
"""
import concurrent.futures
import math
import random

import common
from parts import tests

NAME = "particles"
ENGINE = common.REPO / "Code/BF2"
# The Linux client's own switches (CMakeLists.txt) without its optimiser, which keeps this check's build short.
FLAGS = ["-std=gnu++14", "-fpermissive", "-w", "-O1", "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
         "-fwrapv", "-fms-extensions", "-ffp-contract=off", "-fno-access-control", "-DDEDICATED=0", "-DBF2_NATIVE_X87=1",
         "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1", "-DBF2_GFX_DXVK=1",
         "-DBF2_IMAGE_RENDDX9", "-D_ITERATOR_DEBUG_LEVEL=0", f"-include{ENGINE}/Core/PlatformCompat.h",
         f"-include{ENGINE}/Core/BuildConfig.h"]
SOURCES = ["Geom/ParticleSystem/NSAParticleSystemTemplate.cpp", "Geom/ParticleSystem/ParticleSystemTemplate.cpp",
           "Geom/ParticleSystem/ParticleSystemTemplateType1.cpp", "Geom/ParticleSystem/TrailSystemTemplate.cpp",
           "Math/Mat4.cpp", "Scene/Object/WindManager.cpp"]
DAMAGE = ("pkg/scene/particles.blood", "const STEP: f32 = 0.01\n", "const STEP: f32 = 0.0101\n")
# The part's own tests also look at marks and tracers, which no particle damage touches.
MARK_DAMAGE = ("pkg/scene/marks.blood", "const MOST_ON_GROUND: u64 = 63", "const MOST_ON_GROUND: u64 = 64")
EFFECTS = ["ambient/staticfx/e_samb_onlysmoke", "damagestates/e_dstate_land_fire",
           "damagestates/e_dstate_land_heavysmoke", "impacts/bhits/small/e_bhit_s_concrete",
           "impacts/bhits/small/e_bhit_s_metalsolid", "impacts/bhits/small/e_bhit_s_wood",
           "impacts/explosions/e_exp_grenade/e_exp_grenade", "vehicles/misc/e_flare_decoy/e_flare_decoy",
           "weapons/muzzleflashes/emitters/e_muzz_m16/e_muzz_m16", "weapons/trails/e_rpg_trail/e_rpg_trail"]
KINDS = {"spriteparticlesystem": 0, "meshparticlesystem": 1, "trailsystem": 2, "nonscreenalignedparticlesystem": 4}
SEEDS = 40


def number(x):
    return repr(round(x, 5))


def words(xs):
    return " ".join(number(x) for x in xs)


def turned(r):
    """Three rows of a rotation."""
    a, b = r.uniform(0, 2 * math.pi), r.uniform(-1, 1)
    c, s, d, e = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
    return [[c, 0, -s], [s * e, d, c * e], [s * d, -e, c * d]]


def place(rows, p):
    return "place " + words([*rows[0], 0, *rows[1], 0, *rows[2], 0, *p, 1])


def systems(text):
    """The particle systems of one script: name -> (kind, settings)."""
    out, name = {}, None
    for line in text.splitlines():
        w = line.split()
        if len(w) < 2 or not w[0].lower().startswith("objecttemplate."):
            continue
        command = w[0].lower().removeprefix("objecttemplate.")
        if command == "create":
            kind = KINDS.get(w[1].lower())
            name = w[2].lower() if kind is not None and len(w) > 2 else None
            if name:
                out[name] = (kind, [])
        elif name and not command.startswith("active"):
            # The names of the distributions are the only words both readers want in capitals.
            out[name][1].append(f"{command} {w[1].upper() if 'range' in command else w[1].lower()}")
    return out


def played(name, kind, settings):
    """An effect for ten seconds at 60 ticks a second in a wind, standing still or carried along."""
    r = random.Random(name)
    p = [r.uniform(-50, 50) for _ in range(3)]
    way = [r.uniform(-6, 6) for _ in range(3)] if kind == 2 or r.random() < 0.5 else [0, 0, 0]
    rows = turned(r)
    lines = ["new", "camera " + words(r.uniform(-1, 1) for _ in range(16)), f"effect {kind}", *settings,
             "wind 3.0 0.6 0.0 0.8", place(rows, p), "start", "ground 0.0 1.0 0.0 " + number(1 - p[1])]
    for _ in range(600):
        p = [a + b / 60 for a, b in zip(p, way)]
        lines += [place(rows, p), "tick 0.016666668"]
    return lines


def drawn(seed, kind):
    """Settings by lot, on an emitter that moves, turns, stops, and ticks unevenly."""
    r = random.Random(seed * 8 + kind)
    u = lambda a, b: number(r.uniform(a, b))
    three = lambda a, b: "/".join(u(a, b) for _ in range(3))
    graph = lambda: "/".join([u(-2, 2), u(-2, 2), u(-1.5, 1.5), u(-0.2, 1.2)]) if r.random() < 0.7 else "0/0/0/1"
    yes = lambda p=0.5: "1" if r.random() < p else "0"
    lot = lambda: "/".join([r.choice(["CRD_NONE", "CRD_UNIFORM", "CRD_EXPONENTIAL", "CRD_NORMAL"]), u(-1, 2), u(0, 2), yes()])
    life = r.choice([0.1, 0.5, 1, 2, 4])
    loops = yes(0.4)
    # More trail particles a second than any effect of the game has overrun the ring of the engine itself.
    rate = r.choice([2, 10, 30, 60, 60 if kind == 2 else 900])
    settings = {
        "timetolive": number(life * r.uniform(0.5, 1.5)), "randomtimetolive": number(r.choice([0, 0.3]) * life),
        "emitfrequency": number(rate * r.uniform(0.5, 1.5)), "emittime": number(r.choice([0, 0, 0.2, 1, 3])),
        "islooping": loops, "emitdelay": number(r.choice([0, 0, 0.3])),
        "prewarmtime": "0" if loops == "1" else number(r.choice([0, 0, 0.5, 2])),
        "emittertype": r.choice(["Standard", "RadialDirection", "Radial", "Box"]), "emitradius": three(0, 2),
        "radialdirection": u(0, 360), "randomradialdirection": u(0, 360),
        "emitrangex": lot(), "emitrangey": lot(), "emitrangez": lot(),
        "emitspeed": u(0, 20), "randomspeed": u(0, 5), "emitspeedgraph": graph(), "emitdirection": three(-1, 1),
        "randomdirectionangle": three(0, 90), "gravity": u(-10, 3), "gravitygraph": graph(),
        "airresistance": number(r.choice([0, 0.05, 0.5, 3])), "airresistancegraph": graph(), "islocalsystem": yes(0.3),
        "windaffectionfactor": number(r.choice([0, 0.3, 1])), "rotationgraph": graph(), "particlemaxsize": u(0, 3),
        "randomsize": u(0, 1), "randomintensity": u(0, 1), "sizegraph": graph(), "transparencygraph": graph(),
        "collisionenable": yes(0.4), "collisionspeedalongnormal": u(0, 1), "collisionspeedalongplane": u(0, 1),
        "emitprio": r.choice(["Low", "Medium", "High"]),
    }
    # A series of its own keeps the motions of the other settings as they are without colours.
    paint = random.Random(-1 - seed * 8 - kind)
    shade = lambda: "/".join(number(paint.uniform(0, 1)) for _ in range(3))
    settings |= {"color1": shade(), "color2": shade(), "colorblendgraph": "/".join(number(paint.uniform(-1, 1)) for _ in range(4))}
    if kind == 1:
        settings |= {"randomrotation": three(-180, 180), "randomrotationspeed": three(-300, 300),
                     "rotationspeed": three(-300, 300), "directionalscale": number(r.choice([0, 0, 0.1]))}
    else:
        settings |= {"randomrotation": u(0, 6.3), "randomrotationspeed": u(0, 5), "rotationspeed": u(-3, 3),
                     "animationenable": yes(), "animationframecount": str(r.choice([1, 4, 8, 16])),
                     "animationframecountx": "4", "animationspeed": u(0, 30), "animationplayonce": yes(0.3),
                     "animationrandomizedstartframe": yes()}
    if kind == 2:
        settings |= {"numplanes": str(r.choice([1, 2, 3])), "mintrailvelocity": number(r.choice([0, 0.5, 4]))}
    else:
        settings["alignrotationtospeed"] = yes(0.3)
    rows, p = turned(r), [r.uniform(-50, 50) for _ in range(3)]
    way = [r.uniform(-8, 8) for _ in range(3)]
    lines = ["new", "camera " + words(r.uniform(-1, 1) for _ in range(16)), f"effect {kind}",
             *[f"{k} {v}" for k, v in settings.items()]]
    if r.random() < 0.5:
        lines.append("wind " + words([r.uniform(0, 8), 0.6, 0, 0.8]))
    lines += [place(rows, p), "start", "moving " + words(r.uniform(-1, 1) for _ in range(4)),
              "ground 0.1 0.95 0.2 " + number(-p[1] - r.uniform(-1, 1))]
    for t in range(300):
        p = [a + b / 60 for a, b in zip(p, way)]
        if t % 37 == 20:
            rows = turned(r)
        if t == 200:
            lines.append("stop")
        lines += [place(rows, p), "tick " + number(r.choice([1 / 60, 1 / 60, 1 / 144, 1 / 30, 0.2 if r.random() < 0.05 else 0.012]))]
    return lines


def oracle(ctx):
    program = ctx.work / "particles" / "oracle"
    if not program.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/particles.cpp", *[ENGINE / s for s in SOURCES]], FLAGS, program,
                        includes=[ENGINE / "Platform/Gfx/MacInclude", ENGINE / "Platform/Gfx/Include", ENGINE],
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-Wl,-z,lazy"])
    return program


def compare(ctx, engine, port, folder, label, lines):
    """Particles compared, lines that differ, and the nanoseconds and ticks of each side."""
    script = folder / f"{label}.txt"
    script.write_text("\n".join(lines) + "\n")
    a = ctx.run(["sh", "-c", 'exec "$1" < "$2"', "sh", engine, script])
    out = folder / f"{label}.out"
    b = ctx.run([port, script, out])
    cpp, blood = a.stdout.splitlines(), out.read_text().splitlines()
    out.unlink()
    unequal = sum(x != y for x, y in zip(cpp, blood)) + abs(len(cpp) - len(blood))
    ticks = sum(line.startswith("tick") for line in lines)
    return len(cpp) - ticks, unequal, int(a.stderr.split()[0]), int(b.stdout.split()[0]), ticks


def row(ctx, engine, port, kind, scripts, groups, note, tag):
    """One row over all scripts. Each group of them, by label, must give off particles."""
    folder = ctx.work / "particles" / f"{kind.replace(' ', '-')}-{tag}"
    folder.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        got = dict(zip(scripts, pool.map(lambda s: compare(ctx, engine, port, folder, *s), scripts.items())))
    for name, labels in groups.items():
        if not sum(got[label][0] for label in labels):
            raise common.Failed(f"{name} gave off no particle, so nothing of it was compared")
    particles, unequal, cpp_ns, blood_ns, _ = (sum(column) for column in zip(*got.values()))
    return common.Row(NAME, kind, particles, unequal, cpp_ns / particles, blood_ns / particles, note)


def check(ctx, damaged):
    tag = "damaged" if damaged else "clean"
    engine = oracle(ctx)
    ws = ctx.workspace(f"particles-{tag}", mutations=[DAMAGE] if damaged else [], programs=["check_particles"])
    port = ctx.blood_build(ws, "check_particles.main", ctx.work / "particles" / f"port-{tag}")
    files = [f"objects/effects/{e}.tweak" for e in EFFECTS]
    scripts = ctx.work / "particles" / "data"
    missing = common.unpack(common.mounted_files(ctx.data), files, scripts)
    if missing:
        raise common.Failed(f"not in the game's archives: {', '.join(missing)}")
    effects, groups = {}, {}
    for file in files:
        found = systems((scripts / file).read_text(errors="replace"))
        effects |= {name: played(name, kind, settings) for name, (kind, settings) in found.items()}
        groups[file] = list(found)
    lots = {f"{seed}-{kind}": drawn(seed, kind) for seed in range(SEEDS) for kind in KINDS.values()}
    return [
        row(ctx, engine, port, "ten effects", effects, groups,
            f"every particle of the {len(effects)} emitters of ten effects after every tick for ten seconds; cases are particles", tag),
        row(ctx, engine, port, "drawn settings", lots, {"every emitter": list(lots)},
            f"{len(lots)} emitters with settings by lot, moved, turned, stopped and ticked unevenly", tag),
        tests.run(ctx, NAME, "pkg/scene", MARK_DAMAGE if damaged else None,
                  "the part's own tests of smoke, marks, tracers and empty cases"),
    ]
