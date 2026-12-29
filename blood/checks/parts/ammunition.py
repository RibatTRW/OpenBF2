"""The ammunition of weapons: magazines, firing, reloading and refilling.

The same random scripts are played by the game's own AmmoComp, DefaultAmmoComp, ReplenishingAmmoComp and
GenericFireArm (cpp/ammo.cpp) and by pkg/game/weapons (programs/check_ammo), and every field is printed after every
call. A case is one printed line. The weapons and their numbers are made up here; no game file is read.
"""
import random

import common
from parts import objects

NAME = "ammunition"
SOURCES = [
    *(f"Game/Objects/{f}.cpp" for f in (
        "IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "PerClassTemplateBodies", "WeaponComp",
        "GenericFireArmTemplate", "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle", "Base/BundleTemplate",
        "Game/AnimatedBundle", "Weapons/GenericFireArm", "Weapons/AmmoComponents/AmmoComp",
        "Weapons/AmmoComponents/DefaultAmmoComp", "Weapons/AmmoComponents/ReplenishingAmmoComp")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil", "ObjectPredicator")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "Globals")),
    "Math/Mat4.cpp", "Math/Vec3.cpp", "Game/Utility/Vars.cpp"]
# An empty magazine is not remembered.
DAMAGE = ("pkg/game/weapons/ammo.blood", ".ammo.ran_dry = true", ".ammo.ran_dry = false")
CALLS = {"update": 30, "fire": 14, "fired": 8, "reload": 8, "want": 6, "mayfire": 5, "refill": 6, "give": 4, "signal": 8, "done": 4,
         "ask": 6, "left": 5, "enable": 2, "disable": 1, "queue": 1, "deploy": 1, "heat": 1, "sleep": 1, "stop": 2}


def weapons(r, lines):
    names = ["Rifle", "RIFLE_gl", "Knife"][:r.choice([1, 2, 2, 3])]
    if len(names) == 3 and r.random() < 0.3:
        names[2] = "rifle_GL"  # two weapons of one name: the last one is linked
    soldier = r.choice([1, 1, 2])
    kinds = []
    for name in names:
        refills, only_while_firing = int(r.random() < 0.3), r.randrange(2)
        link = r.choice(["-", r.choice(names).swapcase()]) if len(names) > 1 and not refills else "-"
        if link.lower() == name.lower():
            link = "-"
        size = r.choice([-1, 1, 2, 5, 8, 29, 30, 100])
        lines.append(" ".join(str(v) for v in (
            "gun", refills, name, link, r.choice([-1, 1, 2, 3, 5, 8]), size, r.choice([0, 0, 1]) if size > 0 else 0,
            int(r.random() < 0.35), r.randrange(2), r.randrange(2), r.randrange(2), r.choice([0, 0.5, 1.7, 2, 3, 3.3, 4.6, 6]),
            r.choice([0, 0.4, 1.1]), r.choice([0, 0.7]), r.choice([0, 0.1, 0.25, 1]), r.choice([0, 0.3, 0.55, 0.7, 0.7, 0.7, 0.9, 1]),
            r.choice([-1, 0, 0, 0]), soldier, r.choice([0, 0, 0.05, 0.3, 1]), only_while_firing)))
        kinds.append((refills, only_while_firing))
    return kinds


def script(seed, scenarios, calls):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        kinds = weapons(r, lines)
        lines += [f"init {i}" for i in range(len(kinds))]
        tick = 0
        for _ in range(calls):
            if r.random() < 0.5:
                tick += r.choice([1, 1, 1, 2, 5, 31, 60])
                lines.append(f"tick {tick}")
            i = r.randrange(len(kinds))
            call = r.choices(list(CALLS), CALLS.values())[0]
            if call == "mayfire" and kinds[i] == (1, 0):
                call = "ask"  # it would ask a player, and there is none here
            rest = {"mayfire": f" {r.randrange(2)} 0", "fire": f" {r.choice([1, 1, 1, 2, 3])}", "fired": f" {max(0, tick - r.choice([0, 0, 1, 9, 80]))}", "want": f" {r.randrange(2)}",
                    "refill": f" {r.choice([0, 0.5, 3, 7.7, 20, 50, 100])} {int(r.random() < 0.3)}",
                    "give": f" {r.choice([1, 2, 10, 40])} {int(r.random() < 0.3)}", "deploy": f" {tick + r.choice([0, 5, 40])}",
                    "heat": f" {r.choice([0, 0.5, 1])}"}
            lines.append(f"{call} {i}{rest.get(call, '')}")
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "ammo", SOURCES, "check_ammo", [DAMAGE] if damaged else [], [()], script(37, 150, 200),
                            "magazines, reloads and refills of made-up weapons, every field after every call")]
