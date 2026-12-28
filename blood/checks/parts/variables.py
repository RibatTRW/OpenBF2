"""The HUD information layer: variable names, types and first values, lookups, string updates,
radius checks and kit unlock blinking against the C++ HudInformationLayer.

cpp/variables.cpp compiles the real Game/HudInformationLayer.cpp, Core/EventManager.cpp,
Menu/HudBlinker.cpp and Core/StringUtil.cpp and prints the registered table and the results of
a scripted set of operations. programs/check_variables prints the same from blood/pkg/menu/variables.
No game file is read.
"""
import itertools
import os
import random
import subprocess
import time

import common
from parts import terrain

NAME = "variables"
ENGINE = terrain.ENGINE
FLAGS = [*terrain.FLAGS, "-fno-access-control", "-ffunction-sections", "-fdata-sections", "-D__fastcall=",
         f"-include{ENGINE}/Core/PlatformCompat.h", f"-include{ENGINE}/Core/BuildConfig.h"]
SOURCES = [
    "Game/HudInformationLayer.cpp",
    "Core/EventManager.cpp",
    "Menu/HudBlinker.cpp",
    "Core/StringUtil.cpp",
]
# One line of the Blood registration table changed: the table row must differ.
DAMAGE = ("pkg/menu/variables/vars.blood",
          'register_bool(mut h, "ChatListShow", true)',
          'register_bool(mut h, "ChatListShow", false)')
COMPONENT_SOURCES = [
    "Game/Objects/WarningHudCompTemplate.cpp",
    "Game/Objects/AbilityHudCompTemplate.cpp",
    "Game/Objects/HelpHudCompTemplate.cpp",
    "Game/Objects/WeaponHudCompTemplate.cpp",
    "Game/Objects/VehicleHudCompTemplate.cpp",
    "Game/Objects/VehicleHudIcons.cpp",
    "Math/Vec3.cpp",
    "Core/StringUtil.cpp",
]
COMPONENT_DAMAGE = ("pkg/menu/variables/components.blood",
                    "WarningHud { warning_type: 1, first_sound: \"\", second_sound: \"\", icon: \"\" }",
                    "WarningHud { warning_type: 2, first_sound: \"\", second_sound: \"\", icon: \"\" }")


def build_cpp(ctx):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "oracle"
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/variables.cpp", *(ENGINE / s for s in SOURCES)], FLAGS, engine,
                        includes=[ENGINE],
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    return engine


def play(program, args, out):
    started = time.monotonic()
    with open(out, "wb") as f:
        r = subprocess.run([str(a) for a in (program, *args)], stdout=f, stderr=subprocess.PIPE, timeout=900)
    if r.returncode:
        raise common.Failed(f"{program} stopped with {r.returncode}: {r.stderr.decode(errors='replace').strip()[-600:]}")
    return time.monotonic() - started


def script(seed):
    r = random.Random(seed)
    lines = [
        "findbyid W 0", "findbyid S 1", "findbyid S 2", "findbyid B 4", "findbyid B 5",
        "findbyid F 6", "findbyid B 1", "findbyid S 4", "findbyid F 1", "findbyid I 0",
        "findbyname B ShowIngameHud", "findbyname B ChatListShow", "findbyname B MapZoom",
        "findbyname I MapZoom", "findbyname F FriendlyVictoryAlpha", "findbyname F EnemyVictoryAlpha",
        "findbyname F MenuBackgroundAlpha", "findbyname F CrossHairColorRed", "findbyname F FriendlyTextRed",
        "findbyname S LevelTime", "findbyname W ActiveLevel", "findbyname S ActiveLevel",
        "findbyname B NoSuchVariable", "findbyname F NoSuchVariable", "findbyname S NoSuchVariable",
        "set B ShowIngameHud 0", "get B ShowIngameHud", "set I MapZoom 5", "get I MapZoom",
        "set F FriendlyTextRed 0.25", "get F FriendlyTextRed", "set S LevelTime abc", "get S LevelTime",
        "set F FriendlyVictoryAlpha 0.75", "reset",
        "get B ShowIngameHud", "get I MapZoom", "get F FriendlyVictoryAlpha", "get S LevelTime",
        "update S hello", "update S hello", "update S other", "update W wide", "update W wide",
        "update D", "update d", "update S x", "update W y",
        "radius 0 0 0 3 4 0 5", "radius 0 0 0 3 4 0 4.9999", "radius 1 2 3 1 2 3 0",
        "radius -1 -2 -3 2 1 3 5.5", "radius 0 0 0 0.001 0 0 0.001", "radius 5 5 5 5 5 5 -1",
        "blinkarm 0 1 0", "blinkarm 2 1 1000000", "blink 0.25", "blink 0.25", "blink 0.5",
        "blink 0.25", "blink 0.25", "blink 1.0", "blink 2.0",
    ]
    bools = ["ShowIngameHud", "ChatListShow", "MapShow", "MapStatic", "MapBorderShow", "MapMenuShow",
             "ScoreboardShow", "KitsShow", "MembersShow", "SetupShow"]
    ints = ["MapZoom", "OrderMenuPosX", "OrderMenuPosY", "PlayerTeam"]
    floats = ["FriendlyVictoryAlpha", "EnemyVictoryAlpha", "MenuBackgroundAlpha", "CrossHairColorRed",
              "MenuMapAlpha", "MenuMapIconAlpha", "FriendlyTextRed", "EnemyTextGreen", "Kit0SprintAbility",
              "Kit6SprintAbility", "Kit3UnlockBlinkAlpha"]
    strings = ["LevelTime", "ScoreString", "ServerNameString", "FriendlyCPString", "EnemyCPString",
               "LocalScore", "Team1FlagIconPathString"]
    wides = ["ActiveLevel", "SpawnInfoString", "WinHeadlineString", "Squad1String", "Commander12String"]
    for _ in range(120):
        pick = r.randrange(5)
        if pick == 0:
            n = r.choice(bools)
            lines.append(f"set B {n} {r.choice(['0', '1'])}")
            lines.append(f"get B {n}")
        elif pick == 1:
            n = r.choice(ints)
            lines.append(f"set I {n} {r.randint(-3, 90)}")
            lines.append(f"get I {n}")
        elif pick == 2:
            n = r.choice(floats)
            lines.append(f"set F {n} {r.choice(['0', '0.5', '1', '-2.25', '100.125'])}")
            lines.append(f"get F {n}")
        elif pick == 3:
            n = r.choice(strings)
            lines.append(f"set S {n} {r.choice(['', 'x', 'abc', 'icon.tga', 'two'])}")
            lines.append(f"get S {n}")
        else:
            n = r.choice(wides)
            lines.append(f"set S LevelTime {r.choice(['v', 'bb'])}" if n != "LevelTime" else "get S LevelTime")
            lines.append(f"findbyname W {n}")
            lines.append(f"radius {r.randint(-3, 3)} {r.randint(-3, 3)} {r.randint(-3, 3)} "
                         f"{r.randint(-3, 3)} {r.randint(-3, 3)} {r.randint(-3, 3)} {r.choice(['0', '1', '3.5', '8'])}")
        if r.random() < 0.1:
            lines.append("reset")
    return "\n".join(lines) + "\n"


def build_components(ctx):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "components_oracle"
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/components.cpp", *(ENGINE / s for s in COMPONENT_SOURCES)], FLAGS, engine,
                        includes=[ENGINE],
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    return engine


def compare_components(ctx, damage):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = build_components(ctx)
    tag = "damaged" if damage else "clean"
    port = folder / f"check_components-{tag}"
    ctx.blood_build(ctx.workspace(f"{NAME}-components-{tag}", mutations=damage, programs=["check_components"]),
                    "check_components.main", port)
    files = [folder / f"components-cpp-{tag}.out", folder / f"components-blood-{tag}.out"]
    seconds = [play(engine, (), files[0]), play(port, (), files[1])]
    lines = different = 0
    with open(files[0], "rb") as a, open(files[1], "rb") as b:
        for x, y in itertools.zip_longest(a, b):
            lines += 1
            different += x != y
    if not lines:
        raise common.Failed(f"{NAME}: the component comparison printed nothing")
    return common.Row(NAME, "components", lines, different, seconds[0] * 1e9 / lines, seconds[1] * 1e9 / lines,
                      "HUD component templates: accessors, scripts and runtime sound calls")


def compare(ctx, damage, seed=7331):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = build_cpp(ctx)
    tag = "damaged" if damage else "clean"
    port = folder / f"check_variables-{tag}"
    ctx.blood_build(ctx.workspace(f"{NAME}-{tag}", mutations=damage, programs=["check_variables"]),
                    "check_variables.main", port)
    steps = folder / "script.txt"
    steps.write_text(script(seed))
    lines = different = 0
    seconds = [0.0, 0.0]
    for mode in ((), ("ops", steps)):
        files = [folder / f"{side}-{tag}.out" for side in ("cpp", "blood")]
        seconds[0] += play(engine, mode, files[0])
        seconds[1] += play(port, mode, files[1])
        with open(files[0], "rb") as a, open(files[1], "rb") as b:
            for x, y in itertools.zip_longest(a, b):
                lines += 1
                different += x != y
    if not lines:
        raise common.Failed(f"{NAME}: nothing was printed")
    return common.Row(NAME, "functions", lines, different, seconds[0] * 1e9 / lines, seconds[1] * 1e9 / lines,
                      "variable table, lookups, string updates, radius and kit unlock blink")


def check(ctx, damaged):
    return [compare(ctx, [DAMAGE] if damaged else []),
            compare_components(ctx, [COMPONENT_DAMAGE] if damaged else [])]
