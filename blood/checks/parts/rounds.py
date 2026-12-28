"""The round, flags, spawning and tickets: CombatAreaManager, CombatArea, ControlPoint, ControlPointTemplate,
SpawnPoint, SpawnPointTemplate and TicketHistory in Blood against the game's own C++ classes.

The same random scripts are played by the game's C++ classes (cpp/rounds.cpp) and by
pkg/game/rules/rounds (programs/check_rounds), and every field is printed after every call. The names and numbers
are made up here; no game file is read. The round's own status and timer, and the client's lockstep status events,
have no C++ class with a cheap stand-alone construction and are covered by the part's own Blood tests.
"""
import random

import common
from parts import objects, tests

NAME = "rounds"
SOURCES = [
    *(f"Game/Objects/{f}.cpp" for f in (
        "IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "Base/SimpleObject", "Base/SimpleObjectTemplate",
        "Base/Bundle", "Base/BundleTemplate", "ControlPointTemplate", "SpawnPointTemplate", "SpawnPoint")),
    "Game/Objects/Game/ControlPoint.cpp",
    "Game/GameLogic/CombatAreaManager.cpp", "Game/GameLogic/CombatArea.cpp",
    *(f"Scene/Object/{f}.cpp" for f in ("ObjectManager", "ObjectCache", "Object", "ObjectUtil", "ObjectPredicator")),
    *(f"Core/{f}.cpp" for f in ("EventManager", "System", "Debug", "StringUtil", "SettingsRepostitory", "Globals")),
    "Math/Mat4.cpp", "Math/Vec3.cpp", "Game/Utility/Vars.cpp"]
FLAGS = [*objects.FLAGS, "-fno-access-control"]
DAMAGE = ("pkg/game/rules/rounds/control_point.blood",
          "(1.0 - (extrapolated + cp.take_over_counter)) / size", "(2.0 - (extrapolated + cp.take_over_counter)) / size")
TEST_DAMAGE = ("pkg/game/rules/rounds/round.blood",
               "if w.rules.rounds.round.status is .Playing { w.tick += 1 }", "if w.rules.rounds.round.status is .Playing { w.tick += 2 }")

NAMES = ["Alpha", "Bravo", "CHARLIE", "delta", "Echo", "Foxtrot"]
TEAMS = [0, 1, 2]


def bits(f):
    import struct
    return str(struct.unpack("<I", struct.pack("<f", f))[0])


def f32(r):
    return bits(r.choice([0.0, 1.0, -1.0, 0.5, 0.25, 2.0, 3.0, 10.0, 0.2, 0.9, r.uniform(-500, 500), r.uniform(-4, 4)]))


def cp_template(r):
    """A ControlPointTemplate line: all thirty-nine tokens, floats as bits."""
    name = r.choice(NAMES)
    vals = [f32(r), str(r.choice(TEAMS)), name, str(r.choice([-1, 0, 1, 2, 7])), f32(r), f32(r)]
    vals += [str(int(r.random() < 0.5)) for _ in range(5)]
    vals += [str(r.choice([0, 1, 2])), str(int(r.random() < 0.3)), str(int(r.random() < 0.3)), str(r.choice([0, 1, 2]))]
    vals += [str(r.choice([0, 0, 3, 10])), str(r.choice([0, 0, 4, 12])), str(r.choice([-5, 0, 5]))]
    vals += [str(int(r.random() < 0.7)), str(r.choice([-1, 0, 1, 3])), str(r.choice([-2, 0, 4])), str(r.choice([-2, 0, 4]))]
    vals += [str(r.choice([-2, 0, 4])), str(r.choice([-2, 0, 4])), str(int(r.random() < 0.8))]
    vals += [r.choice(["flag_a", "flag_b", "flag_"]), r.choice(["flag_a", "flag_b", "none"]), r.choice(["flag_c", "none"])]
    vals += [f32(r), f32(r), str(r.choice([-1, 0, 5])), f32(r), f32(r), f32(r)]
    vals += [str(int(r.random() < 0.3)), str(int(r.random() < 0.3)), f32(r), f32(r)]
    return "cpt " + " ".join(vals)


def sp_template(r):
    """A SpawnPointTemplate line: seventeen tokens, floats as bits."""
    scatter = int(r.random() < 0.3)
    enter = 1 if scatter else int(r.random() < 0.3)
    vals = [str(r.randint(0, 1000)), f32(r), f32(r), f32(r), f32(r), str(r.choice([0, 1, 2])), str(4294967295)]
    vals += [str(int(r.random() < 0.8)), str(enter), str(int(r.random() < 0.3)), str(int(r.random() < 0.1))]
    vals += [f32(r), str(scatter), str(int(r.random() < 0.2)), str(int(r.random() < 0.2)), str(int(r.random() < 0.3))]
    return "spt " + " ".join(vals)


def script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines += ["areaadd AreaA", "areaadd AreaB", "areaadd AreaC", "areaadd AreaD"]
        area_pts = [0, 0, 0, 0]
        cps = []
        sps = []
        for _ in range(steps):
            choice = r.random()
            if choice < 0.05:
                lines.append(f"time {r.choice([0.0, 0.25, 1.5, 4.75, 12.0, 40.5])}")
            elif choice < 0.35:
                lines.append(cp_template(r))
                used = set()
                for _ in range(r.choice([0, 0, 1, 2])):
                    for _attempt in range(6):
                        team, group = r.randint(0, 3), r.randint(0, 9)
                        if (team, group) not in used:
                            used.add((team, group))
                            lines.append(f"cpsupply {team} {group} {r.randint(0, 1)}")
                            break
                lines.append(f"cpadd {r.choice(NAMES)}")
                cps.append(len(cps))
            elif cps and choice < 0.65:
                i = r.choice(cps)
                op = r.choice(["cpaddflags", "cpteam", "cpflag", "cprate", "cpreset", "cpupdate", "cpstate", "cpplayer", "cpallow"])
                if op == "cpaddflags":
                    lines.append(f"cpaddflags {i}")
                elif op == "cpteam":
                    lines.append(f"cpteam {i} {r.choice(TEAMS)}")
                elif op == "cpflag":
                    lines.append(f"cpflag {i} {r.choice(TEAMS)} {r.randint(0, 1)}")
                elif op == "cprate":
                    lines.append(f"cprate {i} {f32(r)}")
                elif op == "cpreset":
                    lines.append(f"cpreset {i}")
                elif op == "cpupdate":
                    lines.append(f"cpupdate {i} {f32(r)}")
                elif op == "cpstate":
                    lines.append(f"cpstate {i} {r.choice(TEAMS)}")
                elif op == "cpplayer":
                    lines.append(f"cpplayer {i} {r.randint(-1, 5)}")
                else:
                    lines.append(f"cpallow {i} {r.choice(TEAMS)} {r.randint(0, 1)}")
            elif choice < 0.55:
                lines.append(sp_template(r))
                lines.append("spadd")
                sps.append(len(sps))
            elif sps and choice < 0.75:
                i = r.choice(sps)
                op = r.choice(["spactive", "spoverride", "spprone", "spgroup", "sppos", "spposget", "sprotget"])
                if op in ("spactive", "spoverride", "spprone"):
                    lines.append(f"{op} {i} {r.randint(0, 1)}")
                elif op == "spgroup":
                    lines.append(f"spgroup {i} {r.randint(0, 300)}")
                elif op == "sppos":
                    lines.append(f"sppos {i} {f32(r)} {f32(r)} {f32(r)}")
                elif op == "spposget":
                    lines.append(f"spposget {i} {r.randint(0, 1)}")
                else:
                    lines.append(f"sprotget {i}")
            elif choice < 0.9:
                op = r.choice(["areaadd", "areaactive", "areaset", "areapoint", "areadmg", "areatimer", "areaquery",
                               "areacirc", "areaclose", "areaai", "areaailist"])
                if op == "areaadd":
                    lines.append(f"areaadd {r.choice(NAMES)}")
                elif op == "areaactive":
                    lines.append(f"areaactive {r.choice(NAMES + ['nope'])}")
                elif op == "areaset":
                    lines.append("areaset {} {} {} {} {} {} {} {} {} {} {}".format(
                        r.randint(0, 3), r.randint(0, 1), f32(r), f32(r), f32(r), f32(r), r.choice([0, 4, 5]),
                        r.choice(TEAMS), r.randint(0, 1), r.randint(0, 1), r.choice([0, 1, 3])))
                elif op == "areapoint":
                    at = r.randint(0, 3)
                    area_pts[at] += 1
                    lines.append(f"areapoint {at} {f32(r)} {f32(r)}")
                elif op == "areadmg":
                    lines.append(f"areadmg {r.randint(0, 4)} {f32(r)}")
                elif op == "areatimer":
                    lines.append(f"areatimer {r.randint(0, 4)} {f32(r)}")
                elif op == "areaquery":
                    lines.append(f"areaquery {r.randint(0, 3)} {f32(r)} {f32(r)}")
                elif op == "areacirc":
                    lines.append(f"areacirc {r.randint(0, 3)}")
                elif op == "areaclose":
                    ready = [i for i, n in enumerate(area_pts) if n >= 2]
                    if ready:
                        lines.append(f"areaclose {r.choice(ready)}")
                elif op == "areaai":
                    lines.append("areaai {} {} {}".format(
                        ",".join(str(r.randint(0, 3)) for _ in range(r.randint(1, 3))), f32(r), f32(r)))
                else:
                    lines.append("areaailist")
            else:
                lines.append(f"tadd {r.choice(NAMES)} {r.choice(['gpm_cq', 'gpm_coop'])} {r.choice([16, 32, 64])} "
                             f"{r.choice([0, 1, 2])} {r.choice(TEAMS)} {r.choice(NAMES)} {r.randint(0, 200)} "
                             f"{r.choice(NAMES)} {r.randint(0, 200)}")
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "rounds", SOURCES, "check_rounds", [DAMAGE] if damaged else [], [()],
                            script(60, 80, 60),
                            "flags, capture rate and time, spawn markers and their occupancy, combat areas, and ticket history; every field after every call"),
            tests.run(ctx, NAME, "pkg/game", TEST_DAMAGE if damaged else None, "the round's own status, timer and ticket tests")]
