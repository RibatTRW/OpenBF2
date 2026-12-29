"""How every weapon fires: triggers, bursts, throws, charges, barrels, reloads, heat and changes of weapon.

The same random scripts are played by the game's own GenericFireArm, its fire components and its ammunition
(cpp/firing.cpp) and by pkg/game/weapons (programs/check_firing). After every step both print the calls that were made
and every field, and a case is one printed line. The weapons, names and numbers are made up here; no game file is read.
"""
import math
import random

import common
from parts import ammunition, objects
from parts.objects import bits

NAME = "firing"
SOURCES = [
    *objects.SOURCES,
    *(s for s in ammunition.SOURCES if s not in objects.SOURCES and s != "Scene/Object/Object.cpp"),
    *(f"Game/Objects/Weapons/FireComponents/{f}.cpp" for f in (
        "FireComp", "SingleFireComp", "SpawnObjectFireComp", "ThrownFireComp", "ExplosivesFireComp", "MultiFireComp", "LPFireComp")),
    "Game/Objects/Projectiles/GenericProjectileTemplate.cpp", "Game/Objects/Fx/ParticleTemplate.cpp"]
# A burst no longer ends by itself.
DAMAGE = ("pkg/game/weapons/fire/fire.blood", "", "")
KINDS = ["Single", "Spawner", "Thrown", "Explosives", "Multi", "Laser"]

# Numbers of TemplateMessage: the trigger pulled and held down, let go, and the rest that a weapon hears.
PRESS, HOLD, LET_GO, RELOAD = 7, 8, 9, 10
FIRE, SECOND, FLARE, NO_BUTTON = 8, 31, 47, 64


def vec(x, y, z):
    return f"{bits(x)} {bits(y)} {bits(z)}"


class Script:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []

    def say(self, *words):
        self.lines.append(" ".join(str(w) for w in words))

    def chance(self, p):
        return int(self.r.random() < p)

    def place(self, far=50):
        r = self.r
        a, b = r.uniform(-math.pi, math.pi), r.choice([0, 0, r.uniform(-1.5, 1.5)])
        ca, sa, cb, sb = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
        rows = [ca, 0, -sa, sa * sb, cb, ca * sb, sa * cb, -sb, ca * cb]
        return " ".join(bits(f) for f in rows) + " " + vec(*(r.uniform(-far, far) for _ in range(3)))

    def spread(self):
        r = self.r
        draw = r.choice(["CRD_NONE", "CRD_UNIFORM", "CRD_UNIFORM", "CRD_EXPONENTIAL", "CRD_NORMAL"])
        return f"{draw}/{r.choice([0, 0.1, 0.4, 1.5])}/{r.choice([0, 0.2, 0.7])}/{self.chance(0.2)}"

    # The templates.

    def shells(self):
        r = self.r
        self.projectiles = []
        for name in ("Pellet", "Dart"):
            self.say("kind", name, "Shell", 1, self.chance(0.4), self.chance(0.5), r.choice(["2", self.spread()]),
                     r.choice(["-", "Glow"]), r.choice([0, 1, 2, 3]), r.choice([0, 0, 0.5]))
            self.projectiles.append(name)
        self.say("kind", "Glow", "Shell", 1, 0, 1, "1", "-", 0, 0)

    def gun(self, name, fire):
        r, say = self.r, self.say
        children = []
        if fire == "Explosives" and r.random() < 0.8:
            say("kind", f"{name}Switch", "Other", 1, 0)
            children.append(f"{name}Switch")
        barrels = []
        if fire == "Multi":
            for n in range(r.choice([1, 2, 3])):
                say("kind", f"{name}Pipe{n}", "Bundle", 1, 0)
                barrels.append(f"{name}Pipe{n}")
        ammo = "Default" if r.random() < 0.9 else "-"
        say("kind", name, "Gun", 1, 0, fire, ammo)
        put = lambda prop, *v: say("set", prop, *v)
        shell = r.choice(self.projectiles)
        if fire == "Spawner":
            shell = r.choice(["Crate", "Crate", "Rope", "Hook", shell])
        if shell == "Rope":
            self.ropes.add(name)  # the C++ stops when nobody fires a rope
        if r.random() < 0.95:
            put("projectiletemplate", shell)
        if r.random() < 0.2:
            put("secondaryprojectiletemplate", "Rope")
            self.ropes.add(name)
        put("velocity", r.choice([0, 10, 55.5, 800]))
        put("itemindex", r.randrange(8))
        put("itemtype", r.randrange(4))
        put("weapontype", r.randrange(3))
        for prop, p, values in (("keepprojectiles", 0.2, [1, 3]), ("heataddwhenfire", 0.4, [0.1, 0.35, 1.2]), ("cooldownpersec", 0.5, [0.1, 1, 5]),
                                ("overheatpenalty", 0.4, [0.5, 1, 3]), ("inheritheatfromprimary", 0 if name == "Arm0" else 0.2, [1]), ("hidefirstperson", 0.2, [1]),
                                ("delaytouse", 0.4, [0.1, 0.5]), ("isselectable", 0.2, [0]), ("forcesustainedfire", 0.08, [1]),
                                ("blockinputonrotbundle", 0.2, ["Turret"])):
            if r.random() < p:
                put(prop, r.choice(values))
                if prop == "inheritheatfromprimary":
                    self.cooled_by_first.add(name)
        put("fire.roundsperminute", r.choice([60, 450, 700, 900, 1800, 3000]))
        for rate in r.sample([0, 1, 2], r.choice([1, 1, 2, 3])):
            put("fire.addfirerate", rate)
        for prop, p, value in (("fire.firestartdelay", 0.3, self.spread), ("fire.firelaunchdelay", 0.35, lambda: r.choice([0.05, 0.2, 0.6])),
                               ("fire.altfireinput", 0.3, lambda: "PIAltFire"), ("fire.fireinput", 0.15, lambda: r.choice(["PIAltFire", "PIFlareFire"])),
                               ("fire.ignorefirebutton", 0.1, lambda: r.choice(["PIFire", "PIAltFire"])), ("fire.batchsize", 0.3, lambda: r.choice([2, 3, 8])),
                               ("fire.burstsize", 0.6, lambda: r.choice([2, 3, 5])), ("fire.projectilestartposition", 0.7, lambda: r.choice(["0/0.1/0.8", "0.2/-0.1/1.5"])),
                               ("fire.fireincameradof", 0.5, lambda: 1), ("fire.fireincameradoflocked", 0.2, lambda: 1),
                               ("fire.maxprojectilesinworld", 0.3, lambda: r.choice([1, 2, 5]))):
            if r.random() < p:
                put(prop, value())
        if fire == "Single":
            actions = []
            for _ in range(r.choice([0, 0, 1, 2, 3, 4])):
                words = ("addtimeevent", r.randrange(3), r.randrange(3))
                if r.random() < 0.3:
                    words = r.choice([("hideweaponafterfiringdelay",), ("dropweaponafterfiringdelay",), ("showweaponafterreloaddelay",),
                                      ("hideweaponafterreloaddelay",), ("dropweaponafterreloaddelay",)])
                action = words[2] if len(words) > 1 else {"s": 0, "h": 1, "d": 2}[words[0][0]]
                if actions == [action]:
                    continue  # the C++ takes the only event out and reads on behind the end of the empty list
                actions = [a for a in actions if a != action] + [action]
                put(f"fire.{words[0]}", *words[1:], r.choice([0, 0.1, 0.5]))
            for prop, p, values in (("droplod", 0.3, [0, 2]), ("hidelod", 0.3, [0, 1]), ("busyuntilbuttonrelease", 0.3, [1]), ("onlyfirewhenprone", 0.15, [1])):
                if r.random() < p:
                    put(f"fire.{prop}", r.choice(values))
        if fire == "Thrown":
            for prop, values in (("firelaunchdelaysoft", [0.1, 0.4]), ("timetoreachmaxstrengthslow", [0, 0.5, 2]), ("pullbacktime", [0, 0.1, 0.5]),
                                 ("showweaponafterreloaddelay", [0, 0.3]), ("projectilestartrotation", ["0/90/0", "10/20/-30"]), ("randomrotationspeed", [0, 3.5])):
                if r.random() < 0.6:
                    put(f"fire.{prop}", r.choice(values))
        if fire == "Explosives":
            for prop, values in (("toggleweapontime", [0, 0.2, 0.6]), ("triggerchargestime", [0, 0.1, 0.5]), ("showweaponafterreloaddelay", [0, 0.3])):
                if r.random() < 0.7:
                    put(f"fire.{prop}", r.choice(values))
            if children:
                put("fire.detonatorobject", children[0])
        for barrel in barrels:
            put("fire.addbarrelname", barrel)
        if fire == "Multi" and r.random() < 0.3:
            put("fire.usedummyprojectiles", 1)
        if fire == "Laser" and r.random() < 0.7:
            put("fire.radiomessagedelay", r.choice([0.1, 0.5]))
        if ammo == "Default":
            size = r.choice([-1, 1, 2, 5, 12, 30])
            put("ammo.magsize", size)
            put("ammo.nrofmags", r.choice([-1, 1, 2, 3, 5]))
            for prop, p, values in (("autoreload", 0.5, [1]), ("instantreloadonenable", 0.15, [1]), ("reloadtime", 0.9, [0.2, 1, 2.5]),
                                    ("firstshotextratime", 0.2, [0.3]), ("lastshotextratime", 0.2, [0.4]), ("changemagat", 0.6, [0.3, 0.7]),
                                    ("minimumtimeuntilreload", 0.3, [0.1, 0.5]), ("togglewhennoammo", 0.4, [1]), ("reloadwithoutplayer", 0.3, [1]),
                                    ("reloadamount", 0.2 if size > 0 else 0, [1])):
                if r.random() < p:
                    put(f"ammo.{prop}", r.choice(values))
        parts = []
        for part, p in (("zoom", 0.5), ("recoil", 0.5), ("spread", 0.5), ("target", 0.4), ("moves", 0.6), ("sound", 0.6), ("radio", 0.2)):
            if r.random() < p:
                say("part", part, r.choice([0, 1, 2, 3, 7, r.getrandbits(8)]))
                parts.append(part)
        if children:
            for part in ("moves", "sound"):
                # The C++ stops when only the detonator has a sound or moves and is put away.
                if part in parts and r.random() < 0.7:
                    say("other", children[0], part, r.randrange(4))
        for child in children + barrels:
            say("child", child, self.place(2))

    def templates(self, fires):
        self.kinds = []
        self.shells()
        for name, class_ in (("Crate", "Bundle"), ("Eye", "Camera"), ("Rope", "Rope"), ("Hook", "Hook"), ("Lamp", "Target"), ("Turret", "Turning"),
                             ("Trooper", "Soldier"), ("Bench", "Seat")):
            self.say("kind", name, class_, 1, 0)
        for n, fire in enumerate(fires):
            self.gun(f"Arm{n}", fire)
        names = [line.split()[1] for line in self.lines[self.start:] if line.startswith("kind ")]
        self.index = {name: i for i, name in enumerate(names)}

    # The world, the people and the weapons.

    def make(self, name):
        self.say("make", self.index[name])
        self.made.append(name)
        return len(self.made) - 1

    def scenario(self, fires, steps):
        r, say = self.r, self.say
        self.say("new")
        self.start = len(self.lines)
        self.made = []
        self.cooled_by_first = set()
        self.ropes = set()
        self.tick = r.choice([0, 1, 100, 5000])
        self.throws = "Thrown" in fires
        self.templates(fires)
        self.say("tick", self.tick)
        seated = r.random() < 0.35
        self.carrier = self.make("Bench" if seated else "Trooper")
        self.eye = self.make("Eye")
        self.crate = self.make("Crate")
        self.lamp = self.make("Lamp")
        self.turret = self.make("Turret")
        self.guns = [self.make(f"Arm{n}") for n in range(len(fires))]
        say("place", self.carrier, self.place(300))
        say("hang", self.carrier, self.eye, self.place(2))
        say("hang", self.carrier, self.turret, self.place(2))
        for g in self.guns:
            say("hang", self.turret if seated and r.random() < 0.5 else self.carrier, g, self.place(2))
        for n in range(2):
            say("person", r.randrange(20) + 20 * n, ["Anna", "Bo"][n], r.randint(1, 2))
        say("local", r.choice([0, 0, 0, 1, "-"]))
        self.owner = r.choice([0, 0, 0, 1])
        self.held = self.guns[0]
        for person in (0, 1):
            self.person(person)
        self.facts()
        for g in self.guns:
            say("take", g, self.owner)
        say("on", self.held)
        for _ in range(steps):
            self.step()

    def person(self, number):
        soldier = self.carrier if self.made[self.carrier] == "Trooper" else "-"
        # The C++ stops when who fires has no camera, or the seat of who throws.
        self.say("who", number, self.carrier, soldier, self.eye, self.chance(0.95), self.chance(0.05), self.chance(0.6),
                 self.r.choice([0, 40, 120, 700]), self.chance(0.1), self.chance(0.1), self.r.choice(["-", self.place(300)]))

    def facts(self):
        r, say = self.r, self.say
        self.person(self.owner)
        others = [g for g in self.guns if g != self.held]
        # The first weapon has a heat of its own: with that of the first weapon it would ask itself without end.
        first = self.guns[0] if self.made[self.held] in self.cooled_by_first else self.held
        say("seat", self.carrier, self.owner, r.randint(1, 2), first, r.choice([*others, "-"]), self.eye if self.throws else r.choice([self.eye, "-"]),
            self.chance(0.8),
            "-", self.chance(0.93), r.choice([0, 0, 1, 2]), self.chance(0.8), self.chance(0.8), self.chance(0.1),
            r.choice(["-", "-", str(FIRE), f"{FIRE},{SECOND}"]), "-")

    def around(self):
        r = self.r
        self.say("around", bits(r.choice([-1000.0, -1000.0, 0.0, 400.0])), bits(r.choice([-1000.0, -1000.0, 0.0, 400.0])), r.choice(["-", self.crate, self.lamp]),
                 r.choice(["-", str(self.lamp), f"{self.crate},{self.lamp}"]), self.chance(0.7), self.chance(0.2), bits(r.choice([1.0, 5.0])), self.chance(0.7),
                 r.choice(["-", "-", str(self.crate)]))

    def ticks(self, n, frames=1):
        """Time goes on, with what the game does in each tick: the weapons, the events and the deletions."""
        for _ in range(n):
            self.tick += frames
            self.say("tick", self.tick)
            dt = bits(frames / 30)
            for g in self.guns:
                self.say("update", g, dt, 3)
            if self.r.random() < 0.3:
                self.say("events", dt)
            if self.r.random() < 0.3:
                self.say("flush")

    def switch(self):
        self.say("off", self.held)
        self.held = self.r.choice(self.guns)
        self.facts()
        self.say("on", self.held)

    def step(self):
        r, say = self.r, self.say
        g = self.held if r.random() < 0.9 else r.choice(self.guns)
        remote = self.chance(0.1)
        button = r.choice([FIRE, FIRE, FIRE, SECOND, SECOND, FLARE])
        kind = r.choices(["shoot", "tap", "reload", "switch", "wait", "message", "heat", "sync", "facts", "around", "asks", "small", "camera",
                          "shells", "drop", "kill"],
                         [30, 12, 8, 4, 10, 6, 2, 3, 5, 3, 5, 5, 2, 4, 1, 0.3])[0]
        if kind == "shoot":
            say("button", self.owner, button)
            say("tell", g, PRESS, remote)
            for _ in range(r.choice([1, 3, 8, 15])):
                self.ticks(1, r.choice([1, 1, 1, 2]))
                say("tell", g, HOLD, remote)
            say("tell", g, LET_GO, remote)
            say("button", self.owner, NO_BUTTON)
            self.ticks(r.choice([0, 1, 4]))
        elif kind == "tap":
            say("button", self.owner, button)
            for _ in range(r.choice([1, 2, 3])):
                say("tell", g, r.choice([PRESS, PRESS, HOLD, LET_GO]), remote)
                self.ticks(r.choice([0, 1, 1, 2]))
            say("tell", g, LET_GO, remote)
        elif kind == "reload":
            say("tell", g, RELOAD, remote)
            self.ticks(r.choice([0, 2, 5]), r.choice([1, 5, 15]))
        elif kind == "switch":
            self.switch()
            self.ticks(r.choice([0, 1, 5]))
        elif kind == "wait":
            self.ticks(r.choice([1, 2, 5]), r.choice([1, 10, 45]))
        elif kind == "message":
            say("tell", g, r.choice([3, 11, 11, 12, 27, 28, 66, 71, 6, r.randint(44, 53), r.randint(44, 53), r.randrange(80)]), remote)
        elif kind == "heat":
            say("heat", g, bits(r.choice([0.0, 0.5, 1.0, 1.7])))
        elif kind == "sync":
            say("sync", g, r.randint(0, 6), r.randrange(3), r.randint(0, 3), r.randrange(3), r.getrandbits(5), bits(r.choice([0.0, 0.3, 1.0])))
        elif kind == "facts":
            self.facts()
        elif kind == "around":
            self.around()
            say("speed", self.carrier, vec(r.uniform(-9, 9), r.uniform(-9, 9), r.uniform(-9, 9)))
        elif kind == "asks":
            say("asks", g)
        elif kind == "small":
            ropes = [i for i in self.guns if self.made[i] in self.ropes]
            say(*r.choice([("alone", g, self.chance(0.5)), ("seed", g, r.randrange(1 << 20)), ("bits", g, r.getrandbits(4)), ("sit", g, r.choice([0, 1, 1 if g in ropes else "-"])),
                           ("place", self.carrier, self.place(300)), ("steer", g, r.choice(["-", self.crate])), ("all", bits(1 / 30), r.randrange(3))]))
        elif kind == "camera":
            say("camera", g, r.randrange(4))
        elif kind == "shells":
            say(r.choice(["lost", "adopt", "release"]), g, r.randrange(9))
        elif kind == "drop":
            say("drop", g)
            say("take", g, self.owner)
        elif kind == "kill" and g not in (self.held, self.guns[0]):
            say("kill", g)
            self.guns.remove(g)


def script(seed, scenarios, steps, kinds=KINDS):
    s = Script(seed)
    for n in range(scenarios):
        first = kinds[n % len(kinds)]
        s.scenario([first, *(s.r.choice(kinds) for _ in range(s.r.choice([0, 1, 1, 2])))], steps)
    return "\n".join(s.lines) + "\n"


def check(ctx, damaged):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    if not (folder / "firing").exists():
        # The ropes are played by cpp/firing.cpp, so its bodies come before those of the C++.
        ctx.cxx_compile([common.CHECKS / "cpp/firing.cpp", *(objects.ENGINE / s for s in SOURCES)], objects.FLAGS, folder / "firing",
                        includes=objects.INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-Wl,-z,muldefs", "-pthread"])
    return [objects.compare(ctx, NAME, "firing", SOURCES, "check_firing", [DAMAGE] if damaged else [], [()], script(50, 120, 60),
                            "triggers, reloads and changes of made-up weapons of every kind, every field after every call")]
