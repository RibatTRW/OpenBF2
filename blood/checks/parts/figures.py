"""The HUD figures: blinking, colours, widescreen layout, occupied-vehicle node and data, kit
selection and the ammunition display state.

The same random scripts are played by the game's own HudBlinker family, HudColors tables,
HudWidescreen policy, BfOccupiedVehicleData, BfOccupiedVehicleNode, HudKitSelection, HudAmmo and
HudVehicleInformation (cpp/figures.cpp) and by pkg/menu/figures (programs/check_figures), and every field is printed
after every call. A case is one printed line. The names and numbers are made up here; no game file
is read.
"""
import itertools
import random
import struct
import time

import common
from parts import objects, terrain

NAME = "figures"
ENGINE = terrain.ENGINE
BFMEME = ENGINE / "External/BFMeme"
FLAGS = objects.FLAGS
INCLUDES = objects.INCLUDES
SOURCES = [
    "Menu/HudBlinker.cpp", "Menu/HudColors.cpp", "Menu/HudWidescreen.cpp", "Menu/HudKitSelection.cpp", "Menu/HudAmmo.cpp", "Menu/HudVehicleInformation.cpp", "Core/StringUtil.cpp",
    "Menu/BfOccupiedVehicleData.cpp", "Menu/BfOccupiedVehicleNode.cpp",
    *(f"External/BFMeme/{f}" for f in (
        "Object.cpp", "TypeDescriptor.cpp", "Node.cpp", "Quad.cpp", "Effect.cpp", "Data.cpp",
        "Stream.cpp", "System.cpp", "NodeState.cpp", "NamedObjectRegistry.cpp", "Event.cpp",
        "Function.cpp", "Action.cpp", "../../Math/Vec3.cpp")),
]
COLOR_DAMAGE = ("pkg/menu/figures/colors.blood", "std.f32.from_bits(1059037088)", "std.f32.from_bits(1059037089)")
DAMAGES = {
    "blink": ("pkg/menu/figures/blink.blood", "b.direction = -b.direction", "b.direction = b.direction"),
    "widescreen": ("pkg/menu/figures/widescreen.blood",
                   "let widened = if logical > 800.0 { logical } else { 800.0 }",
                   "let widened = if logical > 800.0 { logical } else { 900.0 }"),
    "occupied": ("pkg/menu/figures/occupied.blood", "if icon > 7 { icon = 7 }", "if icon > 7 { icon = 6 }"),
    "kit": ("pkg/menu/figures/kit.blood", "k.selected_kit[1] = kit", "k.selected_kit[1] = kit + 1"),
    "ammo": ("pkg/menu/figures/ammo.blood", "a.field132 = clips > 1", "a.field132 = clips > 2"),
    "vehicle": ("pkg/menu/figures/vehicle.blood", "v.killed_state = v.game_status != 4", "v.killed_state = v.game_status == 4"),
}


def bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def fb(u):
    return struct.unpack("<f", struct.pack("<I", u & 0xFFFFFFFF))[0]


SPECIAL = [0.0, -0.0, 1.0, -1.0, 0.5, 0.3, 0.7, 0.15, 800.0, 1000.0, 1e9, float("nan"), float("inf"), -float("inf"),
           -4000.0, 4000.0, 1e-30]


def number(r):
    if r.random() < 0.6:
        return bits(r.choice(SPECIAL))
    if r.random() < 0.5:
        return bits(r.uniform(-2.0, 3.0))
    return r.randrange(0, 1 << 32)


def blink_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        count = r.randint(1, 4)
        kinds = []
        forced_no_output = False
        for _ in range(count):
            kind = r.choice("nnhf")
            smooth = 0
            if kind == "f":
                smooth = r.randrange(2)
                has_gate = r.randrange(2) if smooth else 0
                lines.append(f"f {has_gate} {r.randrange(2)} {r.randrange(2)} {r.randrange(2)} {number(r)} {number(r)} {smooth}")
            else:
                has_out = r.randrange(2)
                if not forced_no_output:
                    has_out = 0
                    forced_no_output = True
                lines.append(f"{kind} {r.randrange(2)} {has_out} {number(r)} {number(r)} {number(r)} {number(r)} {r.randrange(2)}")
            kinds.append((kind, smooth))
        for _ in range(steps):
            op = r.random()
            i = r.randrange(count)
            if op < 0.5:
                lines.append(f"up {number(r)}")
            elif op < 0.65:
                lines.append(f"src {i} {number(r)}")
            elif op < 0.78:
                v = bits(r.choice([0.0, 1.0, 0.5, -0.25, 1.5]))
                lines.append(f"out {i} {v}")
            elif op < 0.9:
                floats = [k for k in range(count) if kinds[k][0] == "f" and kinds[k][1] == 1]
                if floats:
                    lines.append(f"gate {r.choice(floats)} {r.randrange(2)}")
            else:
                lines.append(f"up {bits(r.choice([0.0, 0.01, 1 / 30, 0.1, 0.5, 2.0]))}")
    return "\n".join(lines) + "\n"


NAMES = ["IngameHudRight", "BottomRightAnimateHud", "BottomRightStaticHud", "Chat", "IngameHudLeft",
         "BottomLeftStaticHud", "BottomLeftAnimateHud", "Ah1zTVFrame", "F15TVFrame", "F18TVFrame",
         "HavocTVFrame", "Su30TVFrame", "Su34TVFrame", "Z10TVFrame", "WhiteOutScreen", "TicketInfo",
         "WarningIcon", "CloseToMedic", "ParachuteIcon", "MinSizeMap", "VoipList", "IngameChatInput",
         "PlayerNames", "SomethingElse", "ItemSelectionHud", "WarningIconBackground",
         "CloseToMedicBackground", "CloseToRepairBackground", "CloseToRepair", "CloseToAmmoBackground",
         "CloseToAmmo", "CloseToMineBackground", "CloseToMine", "ParachuteBackground", "MedalArea",
         "MinSizeAlpha"]


def widescreen_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    paths = ["mods/bf2", "mods/bf2/", "MODS\\BF2", "/x/mods/bf2", "mods/bf2x", "mods/pr", "x/mods/bf2/",
             "C:\\Games\\BF2\\mods\\bf2\\", "mods/BF2\\", "mods/bf2/extra", "ééééé",
             "C:\\Games\\模组", "C:\\Games\\模组\\mods\\bf2"]
    for _ in range(scenarios):
        lines.append("state")
        lines.append("policy")
        lines.append("mod " + r.choice(paths))
        lines.append("policy")
        for name in NAMES:
            lines.append("names " + name)
        lines.append("attach 1")
        lines.append(f"viewport 1 {bits(1920.0)} {bits(1080.0)}")
        for name in ("IngameHudLeft", "IngameHudRight", "Ah1zTVFrame", "SomethingElse",
                     "CloseToMine", "VoipList"):
            lines.append(f"bounds 1 {name} {number(r)} {number(r)} {number(r)} {number(r)}")
        lines.append("detach 1")
        ids = [0, 1, 2, -3]
        for _ in range(steps):
            op = r.random()
            i = r.choice(ids)
            if op < 0.2:
                lines.append(f"attach {i}")
            elif op < 0.3:
                lines.append(f"detach {i}")
            elif op < 0.55:
                pw = r.choice([0, -1, 1, 800, 1024, 1920, 2560, 3840, 1e-20, float("nan"), float("inf"), 1e38])
                ph = r.choice([0, -1, 1, 600, 768, 1080, 1440, 1600, 1e-20, float("nan"), float("inf"), 1e38])
                lines.append(f"viewport {i} {bits(pw)} {bits(ph)}")
            elif op < 0.65:
                lines.append(f"query {i}")
            elif op < 0.8:
                lines.append("names " + r.choice(NAMES))
            else:
                name = r.choice(NAMES)
                lines.append(f"bounds {i} {name} {number(r)} {number(r)} {number(r)} {number(r)}")
    return "\n".join(lines) + "\n"


def occupied_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    seats = [0, 1, 2, 5, -1]
    for _ in range(scenarios):
        has_name = r.randrange(2)
        name = r.choice(["seat", "Seat_1", "x"])
        lines.append(f"new {r.randrange(2)} {has_name} {name} {r.choice(seats)} {r.choice([0, 16, 32, -8])} {r.choice([0, 12, 24])}")
        lines.append(f"debug {r.randrange(2)}")
        for _ in range(steps):
            op = r.random()
            if op < 0.15:
                lines.append(f"icon {r.choice(seats + [-2, 7])} {r.choice([-5, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 99])}")
            elif op < 0.25:
                hn = r.randrange(2)
                lines.append(f"setname {hn} {r.choice(['a', 'ab', 'seat_2']) if hn else '-'}")
            elif op < 0.35:
                lines.append(f"setdata {r.randrange(2)}")
            elif op < 0.45:
                lines.append(f"int {r.randrange(4)} {r.choice([-100, -1, 0, 5, 40])}")
            elif op < 0.58:
                lines.append(f"bind {r.randrange(3)} {r.randrange(4)} {r.randrange(2)}")
            elif op < 0.85:
                hc = r.randrange(2)
                args = [number(r) for _ in range(5)]
                line = "paint " + " ".join(str(a) for a in args) + f" {hc}"
                if hc:
                    line += " " + " ".join(str(number(r)) for _ in range(5))
                lines.append(line)
            elif op < 0.93:
                lines.append("misc")
            else:
                lines.append("stream")
    return "\n".join(lines) + "\n"


def kit_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {} {} {} {} {} {}".format(
            r.randrange(2), r.randrange(2), r.randrange(2), r.choice([1, 2, 3, 4]),
            r.choice([-1, 0, 1, 2]), r.choice([0, 0, -1, 2]), r.choice([0, 1, 2, 3]),
            r.randrange(2), r.choice([0, 1, 2]), r.randrange(2)))
        lines.append(f"refuse {r.choice([-1, 0, 1, 2, 4, 7, 8, 9])}")
        for _ in range(steps):
            op = r.random()
            if op < 0.05:
                lines.append(f"refuse {r.choice([-1, 0, 1, 2, 4, 7, 8, 9])}")
            elif op < 0.12:
                lines.append("reset")
            elif op < 0.16:
                lines.append("suicide")
            elif op < 0.25:
                lines.append(f"setspawn {r.choice([-8, -1, 0, 3, 7])}")
            elif op < 0.40:
                lines.append(f"selectkit {r.choice([0, 1, 2, 3, 4, 6])}")
            elif op < 0.52:
                lines.append(f"show {r.randrange(2)}")
            elif op < 0.68:
                lines.append(f"cycle {r.choice([1, 2, 4, 6])}")
            elif op < 0.80:
                lines.append(f"setdisp {r.choice([0, 1, 2])}")
            else:
                lines.append(f"selectteam {r.choice([-1, 0, 1, 2])}")
    return "\n".join(lines) + "\n"


def ammo_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {}".format(
            r.randrange(2), r.randrange(2), r.choice([0, 1, 3, 4, 5, 7, 8, 11, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 28, 30]),
            r.randrange(2), r.randrange(2)))
        lines.append(f"a4 {r.randrange(2)}")
        lines.append("f018 1")
        lines.append("f13a 1")
        for _ in range(steps):
            op = r.random()
            if op < 0.16:
                lines.append(f"firerate {r.choice([-2, -1, 0, 1, 5, 9, 42])}")
            elif op < 0.32:
                lines.append(f"pclips {r.choice([-2, -1, 0, 1, 2, 3, 7])}")
            elif op < 0.48:
                lines.append(f"sclips {r.choice([-2, -1, 0, 1, 2, 3, 7])}")
            elif op < 0.66:
                lines.append(f"setmode {r.choice([0, 1, 2, 3, 5, 7, 8, 11, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 28, 30])}")
            elif op < 0.80:
                lines.append(f"hide {r.randrange(2)}")
            elif op < 0.92:
                lines.append(f"pointer {r.randrange(2)}")
            else:
                lines.append("sync")
        lines.append(f"f20 {r.choice([0, 1065353216, 1107296256, 1084227584, 3221225472, 1140555776])}")
        lines.append("sync")
        lines.append("sync")
        lines.append("pointer 1")
        lines.append("pointer 1")
    return "\n".join(lines) + "\n"


def vehicle_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {} {} {}".format(
            r.randrange(2), r.choice([0, 1, 3, 4, 5, 9]), r.randrange(2), r.randrange(2),
            r.randrange(2), r.randrange(2), r.randrange(2)))
        lines.append("set f170 7")
        lines.append("set f294 1")
        lines.append("set gui 5")
        lines.append("set a4 3")
        lines.append("set pass 1")
        lines.append("set turret 1")
        lines.append("set para 1")
        lines.append("set f020 1")
        lines.append(f"set f01c {bits(12.5)}")
        lines.append(f"set f018 {bits(3.25)}")
        lines.append(f"set health {bits(80.0)}")
        lines.append(f"set armor {bits(45.5)}")
        for _ in range(steps):
            op = r.random()
            if op < 0.12:
                lines.append(f"warn {r.choice([0, 1, 2, 3, 7])}")
            elif op < 0.22:
                lines.append("clear")
            elif op < 0.50:
                lines.append(f"reset {r.randrange(2)}")
            elif op < 0.64:
                lines.append(f"medic {r.randrange(2)}")
            elif op < 0.76:
                lines.append(f"repair {r.randrange(2)}")
            elif op < 0.88:
                lines.append(f"ammo {r.randrange(2)}")
            elif op < 0.96:
                lines.append("gui")
            else:
                lines.append("world {} {} {} {} {} {} {}".format(
                    r.randrange(2), r.choice([0, 1, 3, 4, 5, 9]), r.randrange(2), r.randrange(2),
                    r.randrange(2), r.randrange(2), r.randrange(2)))
        lines.append("clear")
        lines.append("reset 0")
        lines.append("clear")
    return "\n".join(lines) + "\n"


SCRIPTS = {"blink": blink_script(41, 80, 30), "widescreen": widescreen_script(42, 40, 40),
           "occupied": occupied_script(43, 60, 30), "kit": kit_script(44, 40, 20),
           "ammo": ammo_script(45, 40, 30), "vehicle": vehicle_script(46, 30, 25)}


def play(program, args, out):
    started = time.monotonic()
    with open(out, "wb") as f:
        r = objects.subprocess.run([str(a) for a in (program, *args)], stdout=f, stderr=objects.subprocess.PIPE, timeout=300)
    if r.returncode:
        raise common.Failed(f"{program} stopped with {r.returncode}: {r.stderr.decode(errors='replace').strip()[-600:]}")
    return time.monotonic() - started


def check(ctx, damaged):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "figures"
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/figures.cpp", *(ENGINE / s for s in SOURCES)], FLAGS, engine,
                        includes=INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    modes = [("colors", None)] + list(SCRIPTS.items())
    rows = []
    clean_port = None
    if not damaged:
        clean_port = folder / "check_figures-clean"
        if not clean_port.exists():
            ctx.blood_build(ctx.workspace("figures-clean", programs=["check_figures"]),
                            "check_figures.main", clean_port)
    for mode, extra in modes:
        if extra is not None:
            steps = folder / f"{mode}.txt"
            steps.write_text(extra)
            args = [mode, str(steps)]
        else:
            args = [mode]
        if damaged:
            mutation = COLOR_DAMAGE if mode == "colors" else DAMAGES[mode]
            port = folder / f"check_figures-damaged-{mode}"
            if not port.exists():
                ctx.blood_build(ctx.workspace(f"figures-damaged-{mode}", mutations=[mutation],
                                              programs=["check_figures"]),
                                "check_figures.main", port)
            tag = "damaged"
        else:
            port = clean_port
            tag = "clean"
        files = [folder / f"{side}-{mode}-{tag}.out" for side in ("cpp", "blood")]
        cpp_seconds = play(engine, args, files[0])
        blood_seconds = play(port, args, files[1])
        lines = different = 0
        with open(files[0], "rb") as a, open(files[1], "rb") as b:
            for x, y in itertools.zip_longest(a, b):
                lines += 1
                different += x != y
        if not lines:
            raise common.Failed(f"{NAME}: nothing was printed for {mode}")
        rows.append(common.Row(NAME, f"functions, {mode}", lines, different,
                               cpp_seconds * 1e9 / lines, blood_seconds * 1e9 / lines,
                               f"{mode}, every field after every call"))
    return rows
