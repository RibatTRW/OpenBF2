"""Projectiles: launch, flight, hits, tracers, trails, their end, and the hand-over from the client's guess to the server's.

The same random scripts are played by the game's own GenericProjectile, GenericProjectileTemplate, PointPhysicsNode,
RotationalPointPhysicsNode, PhysicsNodeManager and GenericProjectileNetworkable (cpp/projectiles.cpp) and by
pkg/game/weapons/projectiles (programs/check_projectiles). A case is one printed line. The templates and their numbers are
made up here; no game file is read.
"""
import math
import random

from parts import objects

NAME = "projectiles"
SOURCES = [
    *(s for s in objects.SOURCES if s not in ("IO/Network/NetworkManager.cpp",)), "Scene/Object/Object.cpp",
    "Game/Objects/Projectiles/GenericProjectile.cpp", "Game/Objects/Projectiles/GenericProjectileTemplate.cpp",
    "Game/Objects/Networkables/GenericProjectileNetworkable.cpp", "Game/Objects/Fx/EffectBundleTemplate.cpp", "Game/Objects/Fx/EffectProperties.cpp",
    *(f"Physics/{f}.cpp" for f in ("StaticPhysicsNode", "PointPhysicsNode", "RotationalPointPhysicsNode", "PhysicsNodeManager", "PhysicsUtil",
                                   "MaterialManager")),
    "Physics/IPhysicsNode.cpp", "Physics/PhysicsNode.cpp", "Game/Objects/Projectiles/IProjectileObject.cpp", "IO/Network/NetworkableBase.cpp",
    "Game/Objects/Fx/ParticleTemplate.cpp",
    "Math/Quat.cpp", "Core/Random.cpp"]

# A round that is over is not told to forget what it hit.
DAMAGE = ("pkg/game/weapons/projectiles/projectile.blood", "w.weapons.projectiles.list[p].hit_material = 0\n    w.weapons.projectiles.list[p].hit_object = .None\n    game", "game")

COLLIDES, UPDATES, VISIBLE, IN_GRID = 0x100, 0x800, 2, 0x400
MESSAGES = [0, 1, 24, 29, 29, 31, 31, 31, 32, 32, 68, 69, 7]
bits = objects.bits


class Script(objects.Script):
    def life(self):
        r = self.r
        kind = r.choice(["CRD_NONE", "CRD_UNIFORM", "CRD_UNIFORM", "CRD_EXPONENTIAL", "CRD_NORMAL"])
        return f"{kind}/{r.choice([0.1, 0.5, 2, 4.5])}/{r.choice([0, 0.25, 1])}/{r.randint(0, 1)}"

    def way(self, most):
        r = self.r
        return " ".join(bits(r.choice([0.0, r.uniform(-most, most), r.uniform(-most, most)])) for _ in range(3))

    def shot(self, name, networked=None):
        """The template of a projectile with some of everything."""
        r = self.r
        body = r.choice(["Point", "Point", "Point", "RotationalPoint", "RotationalPoint", "None"])
        turns = body == "RotationalPoint"
        net = int(r.random() < 0.4) if networked is None else networked
        mesh = bits(r.uniform(0.1, 2)) if turns else r.choice(["-", "-", bits(r.uniform(0.1, 2))])
        moves = r.choice([6, 6, 6, 7, 4, 2])
        self.lines.append(f"template GenericProjectile {name} {r.choice([0, 2, 2, 4])} {moves} {r.randint(0, 1)} {mesh} {net}")
        # The game would stop: it pushes the body of a rocket without asking whether there is one.
        push = [0, 20, 300] if body != "None" and moves & 6 == 6 else [0]
        some = lambda p: r.random() < p
        for key, words, share in (
                ("physicstype", [body], 1), ("mass", [0.02, 0.5, 1, 12], 0.7), ("drag", [0.0, 0.05, 0.4, 2], 0.7),
                ("gravitymodifier", [0, 0.3, 1, 2.5], 0.6), ("othercollisionlod", [-1, 0, 1, 3], 0.3), ("material", [0, 1, 2, 3], 0.6),
                ("damage", [0, 12, 35.5, 400], 0.8), ("mindamage", [-1, 3, 12, 50], 0.5), ("disttostartlosedamage", [0, 5, 60], 0.5),
                ("disttomindamage", [5, 60, 200], 0.5), ("timetoremovetk", [-1, 0, 0.3, 2], 0.4), ("addtoprojectilelist", [1], 0.2),
                ("hasontimeeffect", [0, 1], 0.5), ("invisible", [1], 0.15), ("armingdelay", [0, 0.1, 0.5, 1.7], 0.4), ("startdelay", [0, 0.2], 0.3),
                ("detonateafterprojectilestopped", [1], 0.25), ("detonateafterprojectilestoppedminspeed", [0.125, 2, 40], 0.4),
                ("tracertemplate", ["glow", "glow", "nothing"], 0.4), ("tracerscaler", [0, 1], 0.35), ("maxtracerscaler", [20, 150], 0.3),
                ("mintracerscaler", [1, 7], 0.3), ("tracersizemodifier", [0.5, 1, 3], 0.3), ("tracerconvergedistance", [0, 3, 80], 0.4),
                ("visibleon3dmap", [1], 0.2), ("acceleration", push, 0.35), ("maxspeed", [0, 50, 600], 0.4),
                ("useprojectilecamera", [1], 0.35), ("timetolive", [self.life()], 0.8), ("traileffecttemplate", ["smoke", "foam", "nothing"], 0.4)):
            if some(share):
                self.lines.append(f"prop {key} {r.choice(words)}")
        if some(0.4):
            self.lines.append(f"air {r.choice(['smoke', 'foam'])}")
        if some(0.4):
            self.lines.append(f"wet {bits(r.choice([0.0, 0.25, 0.9]))}")
        for part, share in (("collision", 0.7), ("detonation", 0.7), ("seek", 0.3), ("follow", 0.3), ("ricochet", 0.3), ("pierce", 0.4), ("sound", 0.5)):
            if some(share):
                wait = bits(r.choice([0.0, 0.0, -1.0, 0.7])) if part == "detonation" else bits(0.0)
                self.lines.append(f"slot {part} {r.randint(0, 1)} {r.randint(0, 1)} {r.randint(0, 1)} {r.choice([0, 1, 2, 15])} {wait}")
        if some(0.3):
            self.lines.append(f"entry lens {r.randint(-1, 5)} {self.place()}")
        if some(0.4):
            self.lines.append(f"entry spark {r.randint(-1, 5)} {self.place()}")

    def world(self):
        r = self.r
        self.lines.append("new")
        self.lines += [f"material stuff{i} {int(i == 2)}" for i in range(4)]
        self.lines += ["template EffectBundle smoke 0 0 0 - 0", f"draw {r.choice(['CRD_NONE/-1/0/0', 'CRD_NONE/1/0/0', 'CRD_UNIFORM/-1/3/0'])}", "tpart 9 0",
                       "template EffectBundle foam 0 0 0 - 0", f"draw {self.life()}", "template Camera lens 0 0 0 - 0",
                       "template Bundle spark 0 0 0 - 0", f"tpart 5 {r.randint(0, 1)}", "template PlayerControlObject seat 0 0 0 - 0",
                       "template GenericFireArm gun 0 0 0 - 0", "template Soldier man 0 0 0 - 0"]
        kinds = r.randint(2, 4)
        for i in range(kinds):
            self.shot(r.choice(["pellet", "teargas_can", "flashbang_can", "molotovcocktail", "dart", "AAV_TYPE95guns_Projectile"]) + ("" if i == 0 else str(i)))
        self.first, self.kinds = 7, kinds

    def step(self):
        r, k = self.r, self.k()
        shot = self.first + r.randrange(self.kinds)
        speed = lambda: self.way(r.choice([0.01, 3, 60, 900, 2500]))
        self.tick += r.choice([1, 1, 1, 1, 2, 15])
        now = self.tick / 30
        clock = f"pass {self.tick} {now!r} {self.start + now!r} {bits(1 / 30)}"
        turn = [r.gauss(0, 1) for _ in range(4)]
        long = math.sqrt(sum(t * t for t in turn))
        turn = " ".join(bits(t / long) for t in turn)
        return r.choice([lambda: clock] * 9 + [
            lambda: f"make {shot} {int(r.random() < 0.35)} {self.place()} {speed()}", lambda: f"make {shot} {int(r.random() < 0.35)} {self.place()} {speed()}",
            lambda: f"make {r.choice([4, 5, 6])} 0 {self.place()} {speed()}", lambda: f"create {shot} {r.choice([0, 3, 4])} {self.place()}",
            lambda: f"hang {k} {self.k()}", lambda: f"kill {k}",
            *[lambda: f"launch {k} {r.choice(['-', self.k()])} {r.choice(['-', self.k()])} {r.randint(0, 1)} {r.randint(0, 2)}"] * 4,
            *[lambda: f"hit {k} {r.choice(['-', self.k()])} {speed()} {self.way(1)} {self.way(2)} {r.randint(-1, 5)} {r.randint(0, 5)}"] * 2,
            *[lambda: f"tell {k} {r.choice(MESSAGES)}"] * 3, lambda: f"go {k} {r.randint(0, 1)}",
            lambda: f"bounce {k} {self.way(2)} {speed()} {self.way(1)} {bits(r.uniform(0, 1))}",
            *[lambda: f"through {k} {r.choice(['-', self.k()])} {self.way(2)} {r.randint(0, 3)} {r.randint(0, 5)} {bits(r.uniform(0, 1))}"] * 2,
            lambda: f"damage {k} {self.way(r.choice([5, 80, 900]))}", lambda: f"ask {k}", lambda: f"water {k} {bits(r.choice([0.0, 0.05, 0.4, 3.0]))}",
            lambda: f"aim {k} {r.choice(['-', self.k()])}", *[lambda: f"round {k} {self.k()} {r.randint(0, 1)}"] * 2,
            *[lambda: f"guess {k} {self.k()} {int(r.random() < 0.85)}"] * 2,
            *[lambda: f"predict {k} {int(r.random() < 0.1)} {bits(1000 * now)} {turn} {self.vec()}"] * 3,
            lambda: f"speed {k} {speed()} {self.way(r.choice([0.001, 4, 900]))} {self.way(30)}", lambda: f"off {k} {r.randint(0, 1)} {r.randint(0, 1)}",
        ])()

    def scenario(self, steps):
        self.world()
        self.tick, self.start = 0, self.r.choice([0.0, 512.3, 40000.7])
        self.lines += [self.step() for _ in range(steps)]

    def hand_over(self, ticks):
        """The server's projectile takes over from the client's own guess for the same shot: launch, both fly, then the
        word of the server in every tick. Some are hit, get wet, hang on something or go off on the way."""
        r = self.r
        self.world()
        self.lines = self.lines[:len(self.lines) - self.lines[::-1].index("template Soldier man 0 0 0 - 0")]
        self.shot("grenade", 1)
        self.tick, start = 0, r.choice([0.0, 512.3])
        at, speed = [r.uniform(-300, 300) for _ in range(3)], [r.gauss(0, r.choice([4, 60, 400])) for _ in range(3)]
        words = lambda numbers: " ".join(bits(n) for n in numbers)
        flat = "1065353216 0 0 0 1065353216 0 0 0 1065353216"
        self.lines += [f"make {self.first} 1 {flat} {words(at)} {words(speed)}", "launch 0 - - 0 0"]
        wait = r.choice([0, 1, 4, 9])
        turn = [r.gauss(0, 1) for _ in range(4)]
        for tick in range(ticks):
            self.tick += 1
            now = self.tick / 30
            if tick == wait:
                self.lines += [f"make {self.first} 0 {flat} {words(at)} {words(speed)}", "launch 1 - - 0 0", "guess 1 0 1"]
            if tick >= wait:
                turn = [t + r.gauss(0, 0.1) for t in turn]
                long = math.sqrt(sum(t * t for t in turn))
                place = [a + s * now + r.gauss(0, 0.2) for a, s in zip(at, speed)]
                self.lines.append(f"predict 1 {int(r.random() < 0.03)} {bits(1000 * now)} {words(t / long for t in turn)} {words(place)}")
            self.lines.append(f"pass {self.tick} {now!r} {start + now!r} {bits(1 / 30)}")
            if r.random() < 0.12:
                k = r.randint(0, 2)
                self.lines.append(r.choice([
                    lambda: f"hit {k} - {self.way(60)} {self.way(1)} {self.way(2)} {r.randint(-1, 5)} {r.randint(0, 5)}", lambda: f"water {k} {bits(r.choice([0.05, 3.0]))}",
                    lambda: f"damage {k} {self.way(900)}", lambda: f"tell {k} {r.choice([24, 29, 31])}", lambda: f"go {k} {r.randint(0, 1)}", lambda: f"off {k} 1 0",
                    lambda: f"make {self.first} 1 {flat} {words(at)} {words(speed)}", lambda: f"guess 1 {r.randint(2, 3)} 1", lambda: "guess 1 0 0"])())

    def wears_off(self):
        """The damage at points nearer and farther than where it starts and ends to fall, in the air and under water."""
        r = self.r
        self.world()
        start, end = r.choice([5, 20, 60]), r.choice([80, 200, 400])
        self.lines.append("template GenericProjectile worn 2 6 0 - 0")
        self.lines += [f"prop {key} {value}" for key, value in (
            ("physicstype", "Point"), ("damage", r.choice([12, 35.5, 400])), ("mindamage", r.choice([-1, 3, 10])),
            ("disttostartlosedamage", start), ("disttomindamage", end), ("timetolive", "CRD_NONE/60/0/0"))]
        self.lines += [f"make {self.first + self.kinds} 0 1065353216 0 0 0 1065353216 0 0 0 1065353216 0 0 0 0 0 0", "launch 0 - - 0 0"]
        for wet, unit in ((0.0, 1.0), (0.4, 100.0)):
            self.lines.append(f"water 0 {bits(wet)}")
            for _ in range(6):
                way = [r.gauss(0, 1) for _ in range(3)]
                far = r.uniform(0.5 * start, 1.2 * end) / unit / math.sqrt(sum(f * f for f in way))
                self.lines.append("damage 0 " + " ".join(bits(f * far) for f in way))

    def shoots(self, kinds, each):
        """Every kind of flight there is, from the launch to the end."""
        r = self.r
        self.lines += ["new", "material earth 0", "material wood 0", "material lake 1", "material iron 0"]
        for i in range(kinds):
            turns = i % 4 == 3
            self.lines.append(f"template GenericProjectile kind{i} 2 6 1 {bits(r.uniform(0.05, 0.5))} 0")
            for key, value in (("physicstype", "RotationalPoint" if turns else "Point"), ("mass", r.choice([0.02, 0.6, 3, 15])),
                               ("drag", r.choice([0, 0.01, 0.2, 1.5])), ("gravitymodifier", [1, 0, 0.4, 1.6, 0.05][i % 5]), ("material", i % 4),
                               ("timetolive", f"{['CRD_NONE', 'CRD_UNIFORM', 'CRD_NORMAL', 'CRD_EXPONENTIAL'][i // 4 % 4]}/{r.choice([1.5, 4, 6])}/{r.choice([0, 1])}/0"),
                               ("damage", 20 + i), ("armingdelay", r.choice([0, 0, 0.2]))):
                self.lines.append(f"prop {key} {value}")
            if i % 5 == 4:
                self.lines += [f"prop acceleration {r.choice([40, 250])}", f"prop maxspeed {r.choice([90, 300])}"]
            for part in ("collision", "detonation"):
                self.lines.append(f"slot {part} 0 {i % 2} 0 0 {bits(0.0)}")
        for shot in range(kinds * each):
            kind = shot % kinds
            a, up, fast = r.uniform(-math.pi, math.pi), r.uniform(-0.2, 0.9), r.choice([12, 45, 300, 900])
            ahead = [math.cos(a) * math.cos(up), math.sin(up), math.sin(a) * math.cos(up)]
            place = " ".join(bits(f) for f in (1, 0, 0, 0, 1, 0, 0, 0, 1, r.uniform(-500, 500), r.uniform(100, 130), r.uniform(-500, 500)))
            self.lines.append(f"shoot {kind} {bits(100.0)} {bits(r.uniform(0.2, 0.8))} {r.choice([0, 0, 1, 3, 9])} {place} "
                              + " ".join(bits(f * fast) for f in ahead))


def script(seed, scenarios, steps, kinds, each):
    s = Script(seed)
    for _ in range(scenarios):
        s.scenario(steps)
    for _ in range(scenarios // 2):
        s.hand_over(50)
    for _ in range(scenarios // 10):
        s.wears_off()
    s.shoots(kinds, each)
    return "\n".join(s.lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "projectiles", SOURCES, "check_projectiles", [DAMAGE] if damaged else [], [("pool",), ("no-pool",)],
                            script(51, 200, 150, 20, 50),
                            "launch, hits, tracers, trails, ends and the hand-over from the client's guess, every field after every step; "
                            "and 1,000 shots of 20 made-up kinds, place and speed in every tick and the end")]
