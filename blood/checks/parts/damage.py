"""The armour component: damage states, wrecks, their effects and the template properties that set them up.

The same random scripts are played by the game's own ArmorGLComp and ArmorGLCompTemplate (cpp/damage.cpp) and
by pkg/game/damage (programs/check_damage). Every field and every started or stopped effect is printed after
every call. The templates, names and values are made up here; no game file is read.
"""
import math
import random

import common
from parts import objects

NAME = "damage"
SOURCES = [
    *(f"Game/Objects/{f}.cpp" for f in (
        "IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "PerClassTemplateBodies",
        "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle", "Base/BundleTemplate",
        "GameLogicComp/ArmorGLComp", "GameLogicComp/ArmorGLCompTemplate", "GameLogicComp/DamageEffects")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil", "ObjectPredicator")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "Globals", "EventManager", "SettingsRepostitory")),
    "Game/Utility/Vars.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp"]
# The destroyed-state flag never selects world-space effects.
DAMAGE = ("pkg/game/damage/armor.blood", "w.damage.armors[i].byte188 = found_key == 0 || found_key == -100",
          "w.damage.armors[i].byte188 = false")
WINDOWS_DAMAGE = ("pkg/game/damage/windows.blood", "b.broken[i] = !intact", "b.broken[i] = intact")
EXPLOSION_DAMAGE = ("pkg/game/damage/explosion.blood",
                   "result = 1.0 - (distance - inner_radius) / (radius - inner_radius)",
                   "result = 1.0 + (distance - inner_radius) / (radius - inner_radius)")
EXPLOSION_SOURCES = [
    "Game/GameLogic/GameLogicExplosion.cpp", "Game/Utility/Vars.cpp",
    *(f"Core/{f}.cpp" for f in ("StringUtil", "Debug", "System")),
    "Math/Mat4.cpp", "Math/Vec3.cpp"]
KIT_DAMAGE = ("pkg/game/damage/kit.blood",
              "k.current_ability = if ability > 1.0 { 1.0 } else { ability }",
              "k.current_ability = if ability > 1.0 { 2.0 } else { ability }")
KIT_SOURCES = [
    "Game/Objects/Game/Kit.cpp", "Game/Objects/Game/KitTemplate.cpp", "Game/Objects/Item.cpp",
    "Game/Objects/ItemTemplate.cpp",
    *(f"Game/Objects/{f}.cpp" for f in ("IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate",
                                         "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle",
                                         "Base/BundleTemplate")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "Globals", "EventManager", "SettingsRepostitory")),
    "Math/Mat4.cpp", "Math/Vec3.cpp"]
SUPPLY_DAMAGE = ("pkg/game/damage/supply.blood",
                 "if state.ammo_storage > amount { state.ammo_storage = state.ammo_storage - amount }",
                 "if state.heal_storage > amount { state.ammo_storage = state.ammo_storage - amount }")
SUPPLY_SOURCES = [
    "Game/Objects/Game/SupplyObject.cpp", "Game/Objects/PerClassTemplateBodies.cpp",
    "Game/Objects/ItemTemplate.cpp",
    *(f"Game/Objects/{f}.cpp" for f in ("IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate",
                                         "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle",
                                         "Base/BundleTemplate")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "Globals", "EventManager", "SettingsRepostitory")),
    "Math/Mat4.cpp", "Math/Vec3.cpp"]
DEPOT_DAMAGE = ("pkg/game/damage/depot.blood",
                "state.ammo[i] = state.ammo[i] + dt * template.ammo[i].regeneration",
                "state.ammo[i] = state.ammo[i] - dt * template.ammo[i].regeneration")
DEPOT_SOURCES = ["Game/Objects/Game/SupplyDepot.cpp", *SUPPLY_SOURCES]
SOURCES_WINDOWS = [
    "Game/Objects/Game/DestroyableWindowsBundle.cpp", "Game/Objects/Game/DestroyableWindow.cpp",
    "Game/Objects/TemplateLeaves.cpp",
    *(f"Game/Objects/{f}.cpp" for f in ("IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate",
                                         "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle",
                                         "Base/BundleTemplate")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "Globals", "EventManager", "SettingsRepostitory")),
    "Math/Mat4.cpp", "Math/Vec3.cpp"]
STATES = [-100, -100, -60, -1, 0, 0, 1, 25, 50, 99, 100]


def fl(x):
    return format(float(x), ".9g")


def vec(x, y, z):
    return f"{fl(x)}/{fl(y)}/{fl(z)}"


def Script(seed):
    r = random.Random(seed)
    lines = []
    for _ in range(300):
        soldier = int(r.random() < 0.25)
        lines.append("new")
        names = ["fx_a", "fx_b", "fx_c", "FX_B"][:r.choice([2, 3, 4])]
        for n in dict.fromkeys(n.lower() for n in names):
            lines.append(f"fx {n}")
        live = [n for n in names if n.lower() in {x.lower() for x in names}]
        lines.append(f"tpl Arm_{len(lines)} {soldier}")
        max_hp = r.choice([1.0, 10.0, 20.0, 100.0, 250.0])
        wreck_hp = r.choice([1.0, 5.0, 10.0, 50.0])
        props = [
            ("armor.wreckhitpoints", fl(wreck_hp)),
            ("armor.hitpoints", fl(r.choice([max_hp, max_hp * 0.5, max_hp * 1.5]))),
            ("armor.maxhitpoints", fl(max_hp)),
            ("armor.criticaldamage", fl(r.choice([0.0, 0.2, 0.5, 2.0, 5.0]) * max_hp)),
            ("armor.timetostayaswreck", fl(r.choice([-1.0, 0.0, 1.0, 2.5, 20.0]))),
            ("armor.timetostayafterdestroyed", fl(r.choice([0.0, 0.5, 3.0]))),
            ("armor.canbedestroyed", r.choice(["0", "1", "1"])),
            ("armor.usemmondeath", r.choice(["0", "1", "1"])),
            ("armor.alignlasteffecttohitdirection", r.choice(["0", "1"])),
            ("armor.destroyonspectaculardeath", r.choice(["0", "0", "1"])),
            ("armor.wreckdelay", r.choice([fl(0.0), fl(0.5), fl(0.01)])),
            ("armor.explosiondamage", fl(r.choice([0.0, 0.0, 5.0, 25.0]))),
            ("armor.explosionmaterial", str(r.randint(-2, 20))),
            ("armor.explosionradius", fl(r.choice([0.0, 1.5, 4.0]))),
            ("armor.explosionforce", fl(r.choice([0.0, 10.0, 30.0]))),
            ("armor.explosionforcemax", fl(r.choice([5.0, 10.0, 100.0]))),
            ("armor.wreckexplosiondamage", fl(r.choice([0.0, 0.0, 3.0]))),
            ("armor.wreckexplosionmaterial", str(r.randint(-2, 20))),
            ("armor.wreckexplosionradius", fl(r.choice([0.0, 2.0]))),
            ("armor.wreckexplosionforce", fl(r.choice([0.0, 40.0]))),
            ("armor.hplostwhilecriticaldamage", fl(r.choice([0.0, 0.5, 1.0]))),
            ("armor.canberepairedwhenwreck", r.choice(["0", "1"])),
            ("armor.showdamageasdirt", fl(r.choice([-1.0, 0.0, 0.25]))),
            ("armor.anglemod", fl(r.choice([0.0, 0.5, -0.75]))),
            ("armor.speedmod", fl(r.choice([1.0, 0.5]))),
            ("armor.attackdamage", fl(r.choice([1.0, 2.5]))),
            ("armor.defaultmaterial", str(r.randint(-1, 30))),
        ]
        r.shuffle(props)
        for prop, value in props[:r.randint(12, len(props))]:
            lines.append(f"set {prop} {value}")
        for _ in range(r.randint(1, 3)):
            state = r.choice(STATES)
            name = r.choice([*live, "NoSuch"])
            pos = vec(r.uniform(-3, 3), r.uniform(-3, 3), r.uniform(-3, 3))
            # The effect's direction is a rotation; the check keeps it the identity rotation, where the
            # C++ transform reduces to the owner position plus the offset that Blood computes.
            dirv = vec(0.0, 0.0, 0.0)
            kind = r.choice(["armor.addarmoreffect", "armor.addarmoreffect", "armor.addarmoreffectspectacular",
                             "armor.addwreckarmoreffect"])
            if kind == "armor.addwreckarmoreffect":
                lines.append(f"set {kind} {state} {name} {pos} {dirv}")
            else:
                lines.append(f"set {kind} {state} {name} {pos} {dirv}")
        if r.random() < 0.15:
            lines.append(f"set armor.unknownproperty {r.randint(0, 9)}")
        lines.append("add")
        lines.append(f"where {fl(r.uniform(-5, 5))} {fl(r.uniform(-5, 5))} {fl(r.uniform(-5, 5))}")
        lines.append(f"ground {fl(r.choice([-2.0, 0.0, 1.0, 5.0]))} {fl(r.choice([0.0, 0.5, 2.0]))}")
        lines.append(f"tick {r.randint(0, 500)}")
        lines.append(f"time {fl(r.uniform(0, 100))}")
        tick = r.randint(0, 500)
        hps = [0.0, 0.25 * max_hp, 0.5 * max_hp, max_hp, -0.5 * wreck_hp, -wreck_hp, -1.0, 3.25]
        for _ in range(40):
            op = r.choices(
                ["hp", "hp", "inner", "update", "update", "play", "destroy", "full", "reset", "revive", "spec",
                 "mat", "bone", "dir", "place", "cantk", "dmgtype", "colheight", "accum", "hitnone", "clearfx",
                 "coll", "addcol", "clearcollist", "incol", "invuln", "collflag", "crit", "status", "force",
                 "tick", "time", "where", "ground"],
                [9, 9, 2, 8, 8, 6, 2, 1, 1, 1 if soldier else 0, 3, 2, 2, 3, 2, 1, 1, 2, 2, 1, 1, 4, 4, 1, 1, 1, 1, 1, 1, 2,
                 1, 1, 1, 1])[0]
            if op == "hp":
                lines.append(f"hp {fl(r.choice(hps) + r.choice([0.0, 0.0, 0.5, -0.5]))}")
            elif op == "inner":
                lines.append(f"inner {fl(r.choice(hps))}")
            elif op == "update":
                lines.append(f"update {fl(r.choice([1 / 30, 0.1, 0.5, 1.0, 2.0, 5.0]))}")
            elif op in ("mat", "dmgtype"):
                lines.append(f"{op} {r.randint(-2, 18)}")
            elif op == "bone":
                lines.append(f"bone {r.randint(-2, 12)} {r.randint(0, 1)}")
            elif op == "dir":
                d = [r.choice([0.0, 1.0, -1.0, r.uniform(-2, 2)]) for _ in range(3)]
                lines.append(f"dir {fl(d[0])} {fl(d[1])} {fl(d[2])} {r.randint(0, 1)}")
            elif op == "place":
                lines.append(f"place {fl(r.uniform(-4, 4))} {fl(r.uniform(-4, 4))} {fl(r.uniform(-4, 4))}")
            elif op == "cantk":
                lines.append(f"cantk {r.randint(0, 1)}")
            elif op == "colheight":
                lines.append(f"colheight {fl(r.choice([-1.0, 0.0, 2.5]))}")
            elif op == "accum":
                lines.append(f"accum {fl(r.choice([0.0, 0.5, -1.0, 3.0]))}")
            elif op == "spec":
                lines.append(f"spec {r.randint(0, 1)}")
            elif op == "coll":
                lines.append(f"coll {r.randint(0, 1)} {r.randint(-1, 16)} {r.randint(100, 103)}")
            elif op == "addcol":
                lines.append(f"addcol {r.randint(100, 103)}")
            elif op == "incol":
                lines.append(f"incol {r.randint(100, 103)}")
            elif op == "tick":
                tick += r.choice([0, 1, 5, 45, 200])
                lines.append(f"tick {tick}")
            elif op == "time":
                lines.append(f"time {fl(r.uniform(0, 120))}")
            elif op == "where":
                lines.append(f"where {fl(r.uniform(-8, 8))} {fl(r.uniform(-8, 8))} {fl(r.uniform(-8, 8))}")
            elif op == "ground":
                lines.append(f"ground {fl(r.choice([-2.0, 0.0, 2.0, 6.0]))} {fl(r.choice([0.0, 1.0, 4.0]))}")
            else:
                lines.append(op)
    return "\n".join(lines) + "\n"


def WindowsScript(seed):
    r = random.Random(seed)
    lines = []
    picks = [-2.0, -1.0, 0.0, 0.2, 0.21, 0.5, 1.0, 1.01, 1.5, 1.8, 1.81, 2.5]
    for _ in range(300):
        base = r.choice(["e_destroyableWindow_", "Window_", ""])
        lines.append("name " + base if base else "name")
        lines.append(f"size {fl(r.choice(picks))} {fl(r.choice(picks))} {fl(r.choice(picks))}")
        lines.append("new")
        children = r.randint(0, 8)
        for _ in range(children):
            lines.append(f"part {r.randint(-2, 40)}")
        for _ in range(30):
            op = r.choice(["states", "states", "collide", "collide", "effect", "effect"])
            if op == "states":
                value = r.choice([0, 0xFFFFFFFF, r.getrandbits(32), r.getrandbits(8), r.getrandbits(16)])
                lines.append(f"states {value}")
            elif op == "collide":
                if children:
                    lines.append(f"collide {r.randrange(children)}")
            else:
                lines.append(f"effect {fl(r.choice(picks))} {fl(r.choice(picks))} {fl(r.choice(picks))}")
    return "\n".join(lines) + "\n"


def ExplosionScript(seed):
    r = random.Random(seed)
    lines = []
    values = [0.0, 0.01, 0.1, 0.2, 0.5, 1.0, 2.0, 4.0, 10.0, -1.0, -0.5]
    for _ in range(2000):
        radius = r.choice([0.5, 1.0, 2.0, 4.0, 10.0])
        distance = r.choice(values)
        if r.random() < 0.4:
            distance = r.uniform(-2.0, 14.0)
        lines.append(f"{fl(radius)} {fl(distance)}")
    return "\n".join(lines) + "\n"


def KitScript(seed):
    r = random.Random(seed)
    lines = []
    rates = [-1.0, 0.0, 0.01, 0.05, 0.15, 0.199999]
    for _ in range(300):
        lines.append(f"rate {fl(r.choice(rates))}")
        lines.append(f"geom {r.randint(-2, 5)} {r.randint(-2, 5)}")
        lines.append("new")
        for _ in range(25):
            op = r.choice(["update", "update", "update", "tax", "tax", "set"])
            if op == "tax":
                lines.append(f"tax {fl(r.uniform(-0.2, 1.5))}")
            elif op == "set":
                lines.append(f"set {fl(r.uniform(-1.5, 1.5))}")
            else:
                lines.append(op)
    return "\n".join(lines) + "\n"


def SupplyScript(seed):
    r = random.Random(seed)
    lines = []

    def vals():
        pairs = [-2.0, 0.0, 0.05, 0.1, 0.1000001, 0.2, 0.5, 1.0, 5.0, 10.0]
        return " ".join(fl(r.choice(pairs) if r.random() < 0.6 else r.uniform(-1.0, 8.0)) for _ in range(3))

    for _ in range(300):
        lines.append(f"tpl {fl(r.choice([-1.0, 0.5, 10.0]))} {fl(r.choice([-1.0, 0.5, 10.0]))} "
                     f"{fl(r.choice([-1.0, 0.0, 2.0, 5.0]))} {fl(r.choice([0.0, 0.5, 2.0]))} "
                     f"{fl(r.choice([0.0, 1.0, 3.0]))} {r.randint(0, 1)} {r.randint(0, 1)}")
        lines.append("new " + vals())
        for _ in range(15):
            op = r.choice(["set", "subh", "subh", "suba", "suba"])
            lines.append("set " + vals() if op == "set" else f"{op} {fl(r.uniform(-1.0, 3.0))}")
    return "\n".join(lines) + "\n"


def DepotScript(seed):
    r = random.Random(seed)
    lines = []

    def tpl():
        na, nr = r.randint(1, 3), r.randint(0, 2)
        lines.append(f"tpl {na} {nr} {fl(r.choice([-1.0, 0.0, 0.5, 2.0]))} "
                     f"{fl(r.choice([0.0, 0.25, 1.0]))} {r.randint(0, 1)} {r.randint(0, 1)} {r.choice([0, 1, 2])}")
        for _ in range(na):
            lines.append(f"a {r.randint(0, 2)} {r.choice([-1, 0, 1, 3, 5, 10])} "
                         f"{fl(r.choice([0.5, 1.0, 2.0, 3.0]))} {fl(r.choice([0.0, 0.25, 1.0, 2.0]))}")
        for _ in range(nr):
            lines.append(f"r {r.choice([-1, 0, 1, 3, 5])} "
                         f"{fl(r.choice([0.5, 1.0, 2.0]))} {fl(r.choice([0.0, 0.25, 1.0]))}")
        lines.append(f"health {r.choice([-1, 0, 2, 5, 10])} "
                     f"{fl(r.choice([0.0, 0.5, 2.0]))} {fl(r.choice([0.0, 0.25, 1.0]))}")
        lines.append("mk")
        return na, nr

    for _ in range(300):
        na, nr = tpl()
        lines.append("meta")
        for vid in r.sample([100, 200, 300], 2):
            lines.append(f"vid {vid}")
        for vid in r.sample([100, 200, 300, 400], 3):
            lines.append(f"vtest {vid}")
        for _ in range(12):
            op = r.choice(["set", "set", "seth", "setr", "update", "update", "meta"])
            if op == "set":
                lines.append(f"set {r.randint(0, na - 1)} "
                             f"{fl(r.choice([-1.0, 0.0, 1.0, 5.0, 10.5]))} "
                             f"{fl(r.choice([-2.0, -0.5, -0.0625, 0.0, 0.125, 0.5, 1.0]))}")
            elif op == "seth":
                lines.append(f"seth {fl(r.choice([-1.0, 0.0, 1.0, 3.5, 10.0]))}")
            elif op == "setr":
                if nr > 0:
                    lines.append(f"setr {r.randint(0, nr - 1)} {fl(r.choice([-1.0, 0.0, 2.0, 6.0]))}")
            elif op == "update":
                lines.append(f"update {fl(r.choice([0.0, 0.0625, 0.125, 0.5, 1.0, 2.5, 10.0]))}")
            else:
                lines.append("meta")
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "damage", SOURCES, "check_damage", [DAMAGE] if damaged else [], [()],
                            Script(41), "armour hit points, damage states, wrecks, effects, collisions and template properties"),
            objects.compare(ctx, "windows", "windows", SOURCES_WINDOWS, "check_windows",
                            [WINDOWS_DAMAGE] if damaged else [], [()], WindowsScript(43),
                            "breakable-window masks, broken children and effect template names"),
            objects.compare(ctx, "explosion", "explosion", EXPLOSION_SOURCES, "check_explosion",
                            [EXPLOSION_DAMAGE] if damaged else [], [()], ExplosionScript(47),
                            "explosion radius falloff"),
            objects.compare(ctx, "kit", "kit", KIT_SOURCES, "check_kit",
                            [KIT_DAMAGE] if damaged else [], [()], KitScript(53),
                            "kit ability meter and geometry defaults"),
            objects.compare(ctx, "supply", "supply", SUPPLY_SOURCES, "check_supply",
                            [SUPPLY_DAMAGE] if damaged else [], [()], SupplyScript(59),
                            "supply crate gauges and ability flags"),
            objects.compare(ctx, "depot", "depot", DEPOT_SOURCES, "check_depot",
                            [DEPOT_DAMAGE] if damaged else [], [()], DepotScript(61),
                            "supply depot stock regeneration and menu flags")]
