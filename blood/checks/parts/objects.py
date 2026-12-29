"""The object core: creating, linking, moving, ticking and deleting objects, events, network ids and players.

The same random scripts are played by the game's own ObjectManager, Object, SimpleObject, Bundle, EventManager,
NetworkManager and PlayerManager (cpp/objects.cpp) and by pkg/game (programs/check_objects). After every step both
print the calls that were made and every field, and a case is one printed line. The scripts, names and values are
made up here; no game file is read.
"""
import itertools
import math
import random
import struct
import subprocess
import time

import common
from parts import terrain, tests

NAME = "objects"
ENGINE = terrain.ENGINE
FLAGS = [*terrain.FLAGS, "-fpermissive", "-fms-extensions", "-pthread", f"-include{ENGINE}/Core/PlatformCompat.h",
         f"-include{ENGINE}/Core/BuildConfig.h"]
INCLUDES = [ENGINE, ENGINE / "External/python-embedded/linux", ENGINE / "External/python-embedded/py-src-2.3.4/Include"]
SOURCES = [
    *(f"Scene/Object/{f}.cpp" for f in ("ObjectManager", "ObjectCache", "ObjectUtil", "ObjectPredicator", "PlayerManager")),
    *(f"Game/Objects/{f}.cpp" for f in ("IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "Base/SimpleObject",
                                        "Base/SimpleObjectTemplate", "Base/Bundle", "Base/BundleTemplate")),
    *(f"Core/{f}.cpp" for f in ("EventManager", "System", "Debug", "StringUtil", "SettingsRepostitory", "Globals")),
    "IO/Network/NetworkManager.cpp", "IO/Network/INetworkable.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp", "Game/Utility/Vars.cpp"]

# A new child is not told that its parent can move.
DAMAGE = ("pkg/game/objects/object.blood", "if has(w, id, MOBILE) { update_flags(mut w, child, PARENT_MOBILE, 0) }", "")
# A deleted object is still found by its old id.
TEST_DAMAGE = ("pkg/game/objects/state.blood", "w.objects.list[id.at].generation == id.generation && ", "")

# Flags the classes keep for themselves: a script that set or cleared them would describe a state the game never has.
OWN_FLAGS = 0x303C0000 | 0x20 | 0x01000000 | 0x800000
FREE_FLAGS = [1 << b for b in range(32) if not OWN_FLAGS >> b & 1]
# No bundle here is a GenericFireArm or a GenericProjectile: the C++ side of this check would make a plain Bundle of them.
# The parts that fill weapons/gun and weapons/projectiles compare what those two do differently.
CLASSES = {"P": ["Plain", "LightSource", "OverheadCamera", "Zipline"],
           "S": ["Simple", "GenericFireArm", "GrapplingHookRope", "Soldier", "FreeCamera"],
           "B": ["Bundle", "Bundle", "PlayerControlObject", "Parachute", "Engine", "EffectBundle", "AirDraftEffectBundle", "WheelEffectBundle"]}
WORDS = ["crate", "barrel", "lamp", "cart", "tower", "winch", "raft", "kite"]
PEOPLE = ["Anna", "anna", "Bo", "Cleo", "cleo2", "Dag", "Eli", "12", "Finn"]


def bits(f):
    return str(struct.unpack("<I", struct.pack("<f", f))[0])


class Script:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []

    def flags(self, most=5):
        return sum(self.r.sample(FREE_FLAGS, self.r.randint(0, most)))

    def length(self):
        return bits(self.r.choice([0.0, 1.0, -1.0, 0.5, self.r.uniform(-3, 3), self.r.uniform(-900, 900)]))

    def vec(self):
        return " ".join(self.length() for _ in range(3))

    def place(self):
        r = self.r
        if r.random() < 0.5:
            a, scale = r.uniform(-math.pi, math.pi), r.choice([1.0, 1.0, 0.5, 2.0])
            c, s = math.cos(a) * scale, math.sin(a) * scale
            rows = r.choice([[c, 0, -s, 0, scale, 0, s, 0, c], [1, 0, 0, 0, c, s, 0, -s, c], [c, s, 0, -s, c, 0, 0, 0, 1]])
        elif r.random() < 0.5:
            rows = [1, 0, 0, 0, 1, 0, 0, 0, 1]
        else:
            rows = [r.uniform(-2, 2) for _ in range(9)]
        return " ".join(bits(f) for f in rows) + " " + self.vec()

    def templates(self, drop):
        r = self.r
        self.names, sizes = [], []
        seats = r.random() < 0.3  # vehicles with vehicles on them
        for i in range(r.randint(3, 9)):
            kind = "B" if drop and i == 1 else r.choice("PSSBBBB")
            name = "supply_parachute" if drop and i == 0 else f"{r.choice(['', '', '', 'S_'])}{r.choice(WORDS)}_{i}"
            explode = kind == "B" and r.random() < 0.25
            mesh = r.choice(["-", bits(r.uniform(0, 9)), bits(0.0)])
            node = int(explode or r.random() < 0.5)
            made = "PlayerControlObject" if kind == "B" and seats else r.choice(CLASSES[kind])
            self.lines.append(f"template {kind} {name} {made} {self.flags(8)} {r.randint(0, 255)} "
                              f"{r.choice([0, 0, 1, 2, 30])} {node} {r.randint(0, 1)} {mesh} {r.randint(0, 7)} {self.vec()} {int(explode)}")
            for part in r.sample(range(1, 10), r.choice([0, 0, 1, 2, 3])):
                self.lines.append(f"tpart {part} {r.randint(0, 1)}")
            size = 1
            if kind == "B":
                if r.random() < 0.1:
                    self.lines.append(f"entry {r.choice(['nothing', name])} {r.randint(-1, 9)} {self.place()}")
                for n in range(r.choice([1 if drop and i == 1 else 0, 1, 2, 3])):
                    at = 0 if drop and i == 1 and n == 0 else r.randrange(len(sizes)) if sizes else None
                    if at is None or size + sizes[at] > 10:
                        continue
                    size += sizes[at]
                    self.lines.append(f"entry {self.names[at]} {r.randint(-1, 9)} {self.place()}")
                    if self.names[at].startswith("S_") and r.random() < 0.5:  # a sound named again changes the entry it has
                        self.lines.append(f"entry S_{self.names[at][2:].upper()} {r.randint(-1, 9)} {self.place()}")
            self.names.append(name)
            sizes.append(size)
        if drop:
            self.lines += [f"drops {self.names[1]} -", "create 1 0 -", "create 1 0 -", "drop 0", "flush", "create 1 0 -"]

    def want(self):
        r = self.r
        return r.choice(["any", f"flags:{self.flags(1)}", "flags:512", "flags:2", f"flagsnot:{self.flags(1)}:{self.flags(1)}",
                         f"not:{self.k()}:{self.flags(1)}", f"family:{self.k()}:{self.flags(1)}", "is:Soldier:0",
                         f"is:PlayerControlObject:{self.flags(1)}", "isnot:Soldier:0", f"isnot:PlayerControlObject:{self.flags(1)}",
                         f"hit:{r.choice(['-', self.k()])}:{r.randint(0, 1)}"])

    def k(self):
        return str(self.r.randrange(60))

    def event(self):
        category = self.r.choice(self.heard) if self.r.random() < 0.9 else self.r.randrange(12)
        number = self.r.choice([0, 1, 2, 3, 39])
        return (category, 2) if (category, number) == (5, 1) else (category, number)

    def change(self):
        """A step that may also run inside a call."""
        r, k = self.r, self.k()
        yes = r.randint(0, 1)
        return r.choice([
            lambda: f"create {r.randrange(9)} {r.choice([0, 0, 7, 9])} {r.choice(['-', self.place()])}",
            lambda: f"create {r.randrange(9)} 0 {self.place()}",
            lambda: f"add {k} {self.k()}", lambda: f"add {k} {self.k()}", lambda: f"add {k} {self.k()}",
            lambda: f"detach {k}", lambda: f"kill {k}", lambda: f"drop {k}",
            lambda: f"flags {k} {self.flags(2)} {self.flags(2) & ~0x200}",
            lambda: f"below {k} {self.flags(2)} {self.flags(2) & ~0x200}",
            lambda: f"flags {k} {r.choice([2, 8, 0x400, 0x800, 0x2000])} 0",
            lambda: f"below {k} {r.choice([0, 1])} {r.choice([0, 1])}",
            lambda: f"off {k} {yes}", lambda: f"noai {k} {yes}",
            lambda: f"pos {k} {self.vec()}", lambda: f"abs {k} {self.place()}",
            lambda: f"relpos {k} {self.vec()}", lambda: f"rel {k} {self.place()}",
            lambda: f"name {k} {r.choice(WORDS)}{r.choice(['', '_1', '_X'])}",
            lambda: f"input {k} {r.randint(-1, 9)}", lambda: f"childid {k} {r.randint(-1, 9)}",
            lambda: f"set {k} " + r.choice([f"layer {r.randint(0, 9)}", f"layerid {r.randint(-1, 9)}", f"group {r.randint(0, 9)}",
                                            f"over {yes}", f"tickgroup {r.randint(0, 2)}", f"second {self.vec()}", f"turn {self.vec()}"]),
            lambda: f"tell {k} {r.choice([24, 24, 39, 40, 1])}",
            lambda: f"post {k} {r.choice([24, 39, 3])} {bits(r.choice([0.0, 0.1, 0.5, 2.0]))}",
            lambda: f"unpost {k}",
            lambda: "event {} {} {} {}".format(*self.event(), bits(r.choice([0.0, 0.05, 0.4, 3.0])), r.choice(["-", f"#{r.randint(-9, 99)}", self.k()])),
            lambda: "nextevent {} {} {}".format(*self.event(), r.choice(["-", f"#{r.randint(-9, 99)}", self.k()])),
            lambda: f"active {r.choice(['-', k])}", lambda: f"tick {r.randrange(9)}",
            lambda: f"netdrop {r.randint(1, 30)}",
        ])()

    def question(self):
        r, k = self.r, self.k()
        return r.choice([
            lambda: f"{r.choice(['place', 'back', 'within', 'seen', 'hit', 'root', 'seat', 'above'])} {k}",
            lambda: f"{r.choice(['place', 'back', 'within', 'seen', 'hit', 'root', 'seat', 'above'])} {k}",
            lambda: f"from {k} {self.want()}", lambda: f"children {k} {self.want()} {r.choice(['-', self.want()])}",
            lambda: f"first {k} {r.choice(sum(CLASSES.values(), []))}",
            lambda: f"named {k} {r.choice(self.names)}", lambda: f"find {r.choice(WORDS)}{r.choice(['', '_1', '_x'])}",
            lambda: f"all {self.want()}", lambda: "ingrid", lambda: f"look {r.randrange(4)}", lambda: f"netfind {r.randint(1, 30)}",
        ])()

    def step(self):
        """A step only taken between calls."""
        r, k = self.r, self.k()
        dt = bits(r.choice([1 / 30, 0.1, 0.5, 1.0, r.uniform(0, 2)]))
        return r.choice([
            lambda: f"update {dt} {r.choice([0, 0, 0, 1, 2])}", lambda: f"update {dt} 0", lambda: f"frame {dt}", lambda: f"frame {dt}",
            lambda: "grid", lambda: "grid", lambda: "flush", lambda: "flush", lambda: f"events {dt}", lambda: f"events {dt}",
            lambda: f"listen {self.event()[0]} {r.randrange(4)} {r.randint(-2, 2)}", lambda: f"unlisten {self.event()[0]} {r.randrange(4)}",
            lambda: f"forget {r.randrange(20)}", lambda: f"weak {r.randrange(4)} {k}", lambda: f"level {r.randint(0, 1)}",
            lambda: f"coop {r.randint(0, 1)}", lambda: f"precache {r.randint(0, 1)}",
            lambda: f"drops {r.choice(['-', *self.names])} {r.choice(['-', *self.names])}",
            lambda: f"camera {self.vec()} {bits(r.uniform(100, 900))} {bits(r.choice([1.0, 0.5, 1.2]))}",
            lambda: f"node {k} {r.randint(0, 1)}", lambda: f"response {k} {r.randint(0, 1)}",
            lambda: f"mesh {k} {r.choice(['-', bits(r.uniform(0, 9))])}", lambda: f"armour {k} {r.choice(['-', '4', '5'])}",
            lambda: f"net {k} {r.choice([0, 1, 1, 1])}", lambda: f"net {k} 1", lambda: f"netadd {k} {r.choice([0, 0, r.randint(1, 300)])}",
            lambda: f"part {k} {r.randint(1, 9)} {r.randint(0, 1)}", lambda: f"unpart {k} {r.randint(1, 9)}",
        ])()

    def walk(self):
        """Objects that join and leave the lists of ticks and pictures, also while those are walked."""
        r = self.r
        k, bit = self.k(), r.choice([0x800, 0x2000])
        turn = r.choice([f"flags {k} {bit} 0", f"flags {k} 0 {bit}", f"below {k} {bit} 0", f"below {k} 0 {bit}", f"off {k} {r.randint(0, 1)}"])
        dt = bits(r.choice([1 / 30, 0.1]))
        return r.choice([f"arm {turn}", f"arm {turn}", f"arm {turn}", f"arm {turn}", turn, f"update {dt} 0", f"frame {dt}", f"frame {dt}",
                         f"part {k} {r.randint(1, 9)} 1", f"flags {k} 0 8", f"flags {k} 8 0", self.change()])

    def served(self):
        """Whole families that the server knows, with seats below seats."""
        r = self.r
        k, near = self.k(), r.randint(1, 60)
        return r.choice([f"net {k} 1", f"net {k} 1", f"netadd {k} {r.choice([0, near])}", f"netadd {k} {near}", f"netfind {near}", f"netfind {near}",
                         f"netfind {641 + near}", f"netdrop {near}", f"netdrop {641 + near}", f"add {k} {self.k()}",
                         f"create {r.randrange(9)} 0 -", f"create {r.randrange(9)} {r.choice([near, 641 + near, 65535 + near])} -",
                         f"drop {k}", f"drop {k}", f"detach {k}", f"kill {k}", "flush", "flush"])

    def told(self):
        """Events that wait behind each other, and are forgotten before their time."""
        r = self.r
        self.posted += 1
        return r.choice([f"event {self.heard[0]} 0 {bits(r.choice([0.5, 1.0, 1.0, 2.0]))} {r.choice(['-', self.k()])}"] * 4
                        + [f"forget {r.randint(max(1, self.posted - 8), self.posted)}"] * 2 + [f"events {bits(0.25)}"])

    def objects(self, steps, drop=False):
        """`drop`: the first template is the parachute of a supply drop and hangs under the second one."""
        r = self.r
        self.heard = r.sample(range(12), 2)  # few kinds of events, so that several listeners share one
        self.posted = 0
        self.lines.append("new")
        self.templates(drop)
        theme = None if drop else r.choice([None, None, None, self.walk, self.walk, self.served, self.served, self.told])
        if theme == self.served:  # two of a kind wait in the pool, and the server means the first of them
            self.lines += ["create 0 0 -", "create 0 0 -", "net 0 1", "netadd 0 5", "drop 0", "flush", "net 0 1", "netadd 0 60", "drop 0", "flush",
                           "create 0 5 -"]
        for _ in range(r.randint(1, 5)):
            self.lines.append(f"create {r.randrange(9)} 0 {r.choice(['-', self.place()])}")
        if theme == self.told:
            self.lines.append(f"listen {self.heard[0]} 0 0")
        elif theme:
            self.lines += [f"flags {i} 10240 0" if theme == self.walk else f"net {i} 1" for i in range(12)]
        for _ in range(steps):
            kind = r.random()
            if theme and r.random() < 0.8:
                self.lines.append(theme())
            elif kind < 0.12:
                self.lines.append(f"arm {self.change()}")
            elif kind < 0.5:
                self.lines.append(self.change())
            elif kind < 0.65:
                self.lines.append(self.question())
            else:
                self.lines.append(self.step())
        if not drop and r.random() < 0.5:
            self.lines.append("clear")

    def players(self, steps):
        r = self.r
        self.lines.append("new")
        for _ in range(steps):
            i, n, name = r.randrange(12), r.randint(-1, 9), r.choice(PEOPLE)
            field = r.choice(["team", "team", "squad", "squad", "commander", "leader", "invited", "bot", "remote", "connected",
                              "time", "score", "skill", "deaths", "rank"])
            value = {"team": r.randint(0, 2), "squad": r.randint(0, 3), "invited": r.randint(0, 9), "time": r.randint(-1, 9),
                     "score": r.randint(-5, 5), "skill": r.randint(0, 5), "deaths": r.randint(0, 5), "rank": r.randint(-1, 5)}
            self.lines.append(r.choice([
                f"p-make {n} {name}", f"p-create {n} {name}", f"p-create {n} {name}", f"p-add {i}", f"p-add {i}", f"p-remove {i}",
                f"p-local {i}", f"p-delete {i}", f"p-rename {i} {name}", f"p-dropid {n}", f"p-away {n}", f"p-back {n}",
                f"p-name {r.choice([name, name.upper()])}", f"p-id {n}", r.choice(["p-text", f"p-text {n}", f"p-text {name}", f"p-text {n}x",
                                                                                         f"p-text {n + 2**32}", "p-text 99999999999999999999"]),
                f"p-after {n}", f"p-lists {r.randint(0, 2)} {r.randint(0, 3)}",
                *[f"p-set {i} {field} {value.get(field, r.randint(0, 1))}"] * 9]))


def script(seed, scenarios, steps):
    s = Script(seed)
    for i in range(scenarios):
        if i % 6 == 5:
            s.players(steps)
        else:
            s.objects(steps)
    # A parachute that sleeps in the pool stops the C++ when its level ends, so this one is the last.
    s.objects(steps, drop=True)
    return "\n".join(s.lines) + "\n"


def play(ctx, program, args, out):
    """Runs one side with its output in a file and returns the seconds it took."""
    started = time.monotonic()
    with open(out, "wb") as f:
        r = subprocess.run([str(a) for a in (program, *args)], stdout=f, stderr=subprocess.PIPE, timeout=900)
    if r.returncode:
        raise common.Failed(f"{program} stopped with {r.returncode}: {r.stderr.decode(errors='replace').strip()[-600:]}")
    return time.monotonic() - started


def compare(ctx, name, cpp, sources, program, damage, modes, text, note):
    """One script through both sides, once for each of `modes` (arguments before the script): a row of compared lines."""
    folder = ctx.work / name
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / cpp
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / f"cpp/{cpp}.cpp", *(ENGINE / s for s in sources)], FLAGS, engine,
                        includes=INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    tag = "damaged" if damage else "clean"
    port = folder / f"{program}-{tag}"
    if not port.exists():
        ctx.blood_build(ctx.workspace(f"{name}-{tag}", mutations=damage, programs=[program]), f"{program}.main", port)
    steps = folder / "script.txt"
    steps.write_text(text)
    lines = different = 0
    seconds = [0.0, 0.0]
    for mode in modes:
        files = [folder / f"{side}-{tag}.out" for side in ("cpp", "blood")]
        seconds[0] += play(ctx, engine, [*mode, steps], files[0])
        seconds[1] += play(ctx, port, [*mode, steps], files[1])
        with open(files[0], "rb") as a, open(files[1], "rb") as b:
            for x, y in itertools.zip_longest(a, b):
                lines += 1
                different += x != y
    if not lines:
        raise common.Failed(f"{name}: nothing was printed")
    return common.Row(name, "functions", lines, different, seconds[0] * 1e9 / lines, seconds[1] * 1e9 / lines, note)


def check(ctx, damaged):
    return [compare(ctx, NAME, "objects", SOURCES, "check_objects", [DAMAGE] if damaged else [], [("pool",), ("no-pool",)],
                    script(1229, 240, 60), "creating, linking, moving, ticking and deleting, with and without the pool; events, network ids, players"),
            tests.run(ctx, NAME, "pkg/game", TEST_DAMAGE if damaged else None, "the part's own tests")]
