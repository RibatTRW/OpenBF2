"""Game events and joining: the bytes of every event, how events and long texts get over a connection that loses packets,
what a server says about itself and its map, and the proofs a client sends.

The same random bytes and calls are played by the game's own event classes, GameEventManager, DataBlockManager,
StringManager, ServerInfo, MapInfo, MapList, ClientInfo and ChecksumContext (cpp/events.cpp) and by pkg/game
(programs/check_events). Both print every field they read, every byte they write and what became of each packet; a case is
one printed line. The bytes, names, keys and files are made up here; no game file is read.
"""
import random

import common
from parts import objects, players, tests

NAME = "events"
ENGINE = objects.ENGINE
# Every class of Game/GameEvents and Game/Common that has bytes of its own, in one compile: 60 small files with the same headers.
EVENTS = [*sorted((ENGINE / "Game/GameEvents").glob("*.cpp")),
          *(ENGINE / f"Game/Common/{f}.cpp" for f in ("GameEvent", "CreateObjectEvent", "SpawnGroupEvents", "VoteEvent"))]
SOURCES = [
    *(f"Game/Common/{f}.cpp" for f in ("GameEventManager", "DataBlockManager", "StringManager")),
    *(f"Game/{f}.cpp" for f in ("MapInfo", "MapList", "GameServer/ServerInfo", "GameServer/ClientInfo")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "SettingsRepostitory", "Globals", "EventManager")),
    "IO/BitStream.cpp", "IO/ChecksumContext.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp"]
KEYS = ["External/GameSpy/md5c.c", "External/GameSpy/gcdkey/gcdkeyc.c", "External/GameSpy/nonport.c"]

# The first point of an order is read as x, y and z together.
DAMAGE = ("pkg/game/network/events/wire.blood", "for i in 0..3 { points[i].x = real(mut s, points[i].x) }\n                for i in 0..3 { points[i].y",
          "for i in 0..3 { points[i].y = real(mut s, points[i].y) }\n                for i in 0..3 { points[i].x")
# A new map leaves the objects of the last one where they are.
TEST_DAMAGE = ("pkg/game/network/join/session.blood", "    game.objects.delete_all(mut w)\n", "")

NUMBERS = [n for n in range(1, 70) if n not in (18, 33, 44, 52, 53, 67)]
CREATE_OBJECT = 6
# The kind of a line and a rank can be read and then not written, where the C++ game ends itself.
SENT = [n for n in NUMBERS if n not in (3, 26)]
WORDS = ["gravel", "Harbour", "north_gate", "42", "Zoë", "a b", "", "ridge+line/one=two"]
bits = objects.bits


def signed(m, v):
    m.put(int(v < 0), 1)
    m.put(abs(v), 31)


class Script:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []

    def text(self, most=40):
        r = self.r
        if r.random() < 0.5:
            return r.choice(WORDS).encode("latin-1")
        return bytes(r.randint(1, 255) for _ in range(r.randint(0, most)))

    def digits(self, most=40):
        return self.text(most).hex() or "-"

    def float(self):
        return bits(self.r.choice([0.0, 0.0, 1.0, -1.0, 1e-7, 2e-7, self.r.uniform(-3, 3), self.r.uniform(-4000, 4000), self.r.uniform(-1e9, 1e9)]))

    def event(self, number, short=0.05):
        """A number and what follows: anything, mostly nothing, mostly everything, or cut off."""
        r = self.r
        size = r.choice([64, 64, 280])
        if r.random() < short:
            size = r.randint(0, 24)
        n = 8 * size
        value = r.choice([r.getrandbits, r.getrandbits, r.getrandbits, lambda n: r.getrandbits(n) & r.getrandbits(n) & r.getrandbits(n),
                          lambda n: r.getrandbits(n) | r.getrandbits(n) | r.getrandbits(n), lambda n: 0, lambda n: (1 << n) - 1])(n) if n else 0
        value = (value << 7 | number) & (1 << n + 8) - 1
        # A player's name always takes 32 bytes. Blood does not keep what follows its end, and nobody but its writer sends it.
        if number in (5, 12):
            for at in range(56 if number == 5 else 15, 8 * size, 8):
                if at >= (56 if number == 5 else 15) + 31 * 8 or value >> at & 255 == 0:
                    value &= (1 << at) - 1
                    break
        return value.to_bytes(size + 1, "little").hex()

    def sent(self):
        """Any event that goes into the queue. A chat text shorter than its own tail is left out: C++ reads in front of it."""
        number = self.r.choice(SENT)
        e = bytearray.fromhex(self.event(number, 0))
        if number == 15 and e[0] & 128 and e[1] < 12:
            e[1] += 12
        return e.hex()

    def events(self, each):
        r = self.r
        for _ in range(each):
            # An object is made at a place and with a turn that are only sent when they are not nearly zero.
            m = players.Message()
            m.put(CREATE_OBJECT, 7)
            m.put(r.getrandbits(50), 50)
            m.put(0, 1)
            for _ in range(2):
                m.put(1, 1)
                near = r.random() < 0.7
                for _ in range(3):
                    m.put(int(bits(r.choice([0.0, 1.1e-7, -1.1e-7, 1.5e-7, -1.5e-7])) if near else self.float()), 32)
            self.lines.append(f"event {m.hex()} 0 0 0")
        for number in [*NUMBERS, 0, 18, 33, 44, 52, 53, 67, 70, 127]:
            for _ in range(each if number in NUMBERS else 5):
                self.lines.append(f"event {self.event(number)} {self.float()} {self.float()} {self.float()}")

    def connection(self, steps):
        """Two ends that tell each other things while some packets get lost."""
        r = self.r
        self.lines.append("ends")
        packets, untold = {"a": 0, "b": 0}, {"a": [], "b": []}
        lose = r.choice([0.0, 0.1, 0.5, 0.9])
        # Now and then so little is confirmed that no more blocks may be on their way.
        told = r.choice([0.85, 0.85, 0.99])
        for _ in range(steps):
            e = r.choice("aaab")
            what = r.random()
            if what < 0.25:
                self.lines += [f"push {e} {self.sent()}" for _ in range(r.choice([1, 1, 3, 40]))]
            elif what < 0.33:
                size = r.choice([1, 62, 63, 64, 189, 190, r.randint(1, 900)])
                self.lines.append(f"block {e} {r.choice([0, 2, 5, 7, r.getrandbits(32)])} {r.randbytes(size).hex()}")
            elif what < 0.41:
                self.lines.append(f"chat {e} {r.choice([0, 1, 4, -1, r.randint(-9**9, 9**9)])} {r.randint(0, 5)} {r.randint(-1, 255)} {r.randint(0, 255)} "
                                  f"{r.randint(0, 255)} {r.randbytes(r.choice([0, 1, 51, 52, 63, 243, r.randint(1, 243)])).hex() or '-'}")
            elif what < 0.55:
                self.lines.append(f"update {e}")
            elif what < told:
                before = r.choice([0, 1, 7, 90])
                self.lines.append(f"pack {e} {r.choice([12, 14, 40, 120, 400, 400, 1300])} {before}")
                n = packets[e]
                packets[e] += 1
                arrives = r.random() >= lose
                untold[e].append((n, arrives))
                if arrives:
                    self.lines.append(f"get {e} {n} {before}")
                if r.random() < 0.03:  # the same block a second time
                    self.lines.append(f"get {e} {n} {before}")
            elif untold[e]:
                for n, arrives in untold[e][:r.choice([1, 1, 2, 9])]:
                    self.lines.append(f"tell {e} {n} {int(arrives)}")
                    untold[e] = untold[e][1:]

    def told(self, m, text):
        m.put(len(text), 16)
        m.put(int.from_bytes(text, "little"), 8 * len(text))

    def server(self):
        r, m = self.r, players.Message()
        self.told(m, self.text())
        lines = r.choice([0, 1, 3])
        m.put(lines, 16)
        for _ in range(lines):
            self.told(m, self.text(200))
        flags = lambda n: m.put(r.getrandbits(n), n)
        number = lambda: signed(m, r.choice([0, 1, -1, 30, r.randint(-2**31 + 1, 2**31 - 1)]))
        flags(7 + 32 + 16 + 16)
        number()
        flags(16)
        for _ in range(3):
            number()
        flags(2 + 16 + 4)
        for _ in range(5):
            number()
        flags(2)
        for _ in range(3):
            number()
        self.lines.append(f"server {m.hex()}")

    def map(self):
        r, m = self.r, players.Message()
        for _ in range(3):
            self.told(m, self.text())
        signed(m, r.randint(-5, 300))
        m.put(r.getrandbits(1), 1)
        signed(m, r.randint(-1, 9))
        m.put(r.getrandbits(2), 2)
        self.lines.append(f"map {m.hex()}")

    def maps(self):
        r, m = self.r, players.Message()
        count = r.choice([0, 1, 2, 30])
        m.put(count, 16)
        m.put(r.randint(0, 40), 16)
        for _ in range(count):
            self.told(m, self.text())
            self.told(m, self.text())
            m.put(r.choice([16, 32, 64, r.getrandbits(16)]), 16)
        self.lines.append(f"maps {m.hex()}")

    def proofs(self):
        r = self.r
        self.lines.append(f"client {self.digits(90)} {self.digits(50)} {r.getrandbits(32)} {r.choice([0, 7, -7, r.randint(-2**31 + 1, 2**31 - 1)])} "
                          f"{r.choice([self.digits(110), bytes(r.choice(b'aB9+/=') for _ in range(r.randint(1, 100))).hex()])} {r.randint(0, 1)}")
        key = "".join(r.choice("ABCDEFGHJKLMNPQRSTUVWXYZ23456789-") for _ in range(r.randint(1, 24)))
        self.lines.append(f"answer {key} {bytes(r.randint(1, 255) for _ in range(r.randint(1, 10))).hex()} {r.choice([0, 65535, r.getrandbits(32) & 0x7FFFFFFF, r.getrandbits(32) & 0x7FFF7FFF])}")
        angle = lambda: bits(r.choice([0.0, 90.0, -180.0, 45.0, r.uniform(-360, 360), r.uniform(-1, 1)]))
        self.lines.append(f"turned {angle()} {angle()} {angle()}")

    def sums(self, folder, n):
        """Scripts of which some are missing, and archives of every length around the blocks that are read."""
        r = self.r
        scripts = folder / f"{n}"
        (scripts / "levels/Ridge").mkdir(parents=True, exist_ok=True)
        for name in ("ClientArchives.con", "ServerArchives.con", "Init.con", "GameLogicInit.con"):
            if r.random() < 0.8:
                (scripts / name).write_bytes(r.randbytes(r.choice([1, 100, 5000])))
        archives = []
        for name in r.sample(["Common_a.zip", "common_B.zip", "menu.zip", "levels/Ridge/server.zip", "levels/Ridge/client.zip"], r.randint(0, 5)):
            block = 0x4000
            (scripts / name).write_bytes(r.randbytes(r.choice([0, 1, block - 1, block, block + 1, 10 * block, 11 * block + 5, r.randint(1, 30 * block)])))
            archives.append(str(scripts / name))
        if r.random() < 0.2:
            archives.append(str(scripts / "gone.zip"))
        self.lines.append(" ".join(["sums", str(r.randint(-1, 9)), str(scripts), *archives]))


def script(seed, folder, each=1000, connections=400, steps=150):
    s = Script(seed)
    s.events(each)
    for _ in range(connections):
        s.connection(steps)
    for n in range(300):
        s.server()
        s.map()
        s.maps()
        s.proofs()
        if n < 60:
            s.sums(folder, n)
    return "\n".join(s.lines) + "\n"


def build(ctx):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "events"
    if not engine.exists():
        together = folder / "all_events.cpp"
        # Several files keep a helper of the same name for themselves.
        own = ("bitsToHold", "writeRangedBits", "squadManagerIface", "riddenRopeContainer", "manager")
        together.write_text("#include <cstdio>\n" + "".join(
            "".join(f"#define {n} {n}{i}\n" for n in own) + f'#include "{f}"\n' + "".join(f"#undef {n}\n" for n in own) for i, f in enumerate(EVENTS)))
        # The key library is C: its files are read as C++ with C names.
        keys = folder / "keys.cpp"
        keys.write_text('#include <algorithm>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\n#include <ctime>\nusing std::max;\nusing std::min;\n' + "".join(f'extern "C" {{\n#include "{ENGINE / f}"\n}}\n' for f in KEYS))
        ctx.cxx_compile([common.CHECKS / "cpp/events.cpp", together, keys, *(ENGINE / s for s in SOURCES)], objects.FLAGS, engine,
                        includes=objects.INCLUDES, link=players.LINK)
    return folder


def check(ctx, damaged):
    folder = build(ctx)
    return [objects.compare(ctx, NAME, "events", SOURCES, "check_events", [DAMAGE] if damaged else [], [()], script(6700, folder / "files"),
                            "all 60 events, blocks and chat over lossy connections, server and map descriptions, and proofs"),
            tests.run(ctx, NAME, "check_joining", TEST_DAMAGE if damaged else None, "a stay on a server: loading, a new map, leaving",
                      programs=["check_joining"])]
