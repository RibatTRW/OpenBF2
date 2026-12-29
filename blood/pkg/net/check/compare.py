#!/usr/bin/env python3
"""Plays random scripts through the game's own network classes and through `net script`.

    python3 compare.py ORACLE NET [--seeds 8] [--lines 6000] [--work FOLDER]

ORACLE is oracle.cpp built with oracle.mk, NET is `blood build net_check.main`. Every line of a script is one
call; both programs print every field of the class after it, and every field has to be equal. Each seed
makes five scripts: bit streams, actions, memory streams, a healthy connection, and one whose messages
come damaged, cut, repeated or made up. The exit code is 0 only when nothing differs.
"""
import argparse
import concurrent.futures
import pathlib
import random
import struct
import subprocess
import sys
import zlib

VERSION = 0x150C5100
SERVER = 16697


def bits_of(value):
    return "%x" % struct.unpack("<I", struct.pack("<f", value))[0]


class Bits:
    """A message, lowest bit first."""

    def __init__(self):
        self.value, self.size = 0, 0

    def put(self, value, n):
        self.value |= (value & ((1 << n) - 1)) << self.size
        self.size += n
        return self

    def bytes(self):
        return self.value.to_bytes((self.size + 7) // 8, "little")


def number(r):
    kind = r.random()
    if kind < 0.1:
        return r.choice([0.0, -0.0, 1.0, -1.0, 0.5, 1e-9, -1e-9, 1e9, -1e9, 1e30])
    if kind < 0.3:
        return r.uniform(-1, 1)
    return r.uniform(-1500, 1500)


def vector(r):
    return " ".join(bits_of(number(r)) for _ in range(3))


def direction(r):
    v = [r.gauss(0, 1) for _ in range(3)]
    if r.random() < 0.1:
        v = r.choice([[0, 0, 1], [0, 0, -1], [1, 0, 0], [0, -1, 0], [-1, 0, 0], [0, 0, 1.5], [0, 0, 0]])
        return " ".join(bits_of(c) for c in v)
    length = sum(c * c for c in v) ** 0.5
    return " ".join(bits_of(c / length) for c in v)


def turn(r):
    v = [r.gauss(0, 1) for _ in range(4)]
    if r.random() < 0.1:
        v = r.choice([[0, 0, 0, 1], [1, 0, 0, 0], [0, 0, 0, -1], [0, -1, 0, 0], [0.5, 0.5, 0.5, 0.5]])
    length = sum(c * c for c in v) ** 0.5 * (1 if r.random() < 0.9 else r.uniform(0.3, 2))
    return " ".join(bits_of(c / length) for c in v)


def some_bytes(r, most):
    return r.randbytes(r.randint(1, most)).hex()


def bit_script(r, lines):
    out = []
    while len(out) < lines:
        size = r.choice([1, 9, 64, 200, 512])
        out.append(f"b start {size} {r.choice([0, 0, size * 8 - r.randint(0, 7)])}")
        fields = []
        for _ in range(r.randint(1, 30)):
            k = r.randrange(9)
            n = r.randint(1, 32)
            packing = f"{r.randrange(3)} {bits_of(r.choice([0.001, 0.01, 0.1, 1.0, 1 / 3]))} {vector(r)}"
            wide = r.randint(2, 32) if r.random() < 0.5 else r.randint(6, 12)
            if k < 3:
                out.append(f"b put {r.getrandbits(32)} {n}")
                fields.append(f"b take {n}")
            elif k == 3:
                b = some_bytes(r, 24)
                n = r.randint(1, len(b) * 4)
                out.append(f"b puts {b} {n}")
                fields.append(f"b takes {n}")
            elif k == 4:
                out.append(f"b vec {packing} {vector(r)}")
                fields.append(f"b getvec {packing}")
            elif k == 5:
                out.append(f"b dir {wide} {direction(r)}")
                fields.append(f"b getdir {wide}")
            elif k == 6:
                out.append(f"b turn {wide} {turn(r)}")
                fields.append(f"b getturn {wide}")
            elif k == 7:
                out.append(f"b turn3 {wide} {turn(r)}")
                fields.append(f"b getturn3 {wide}")
            else:
                out.append(r.choice([
                    f"b skip {r.randint(0, 40)}", f"b back {r.randint(0, 200)} 1", "b return", "b forget",
                    f"b go {r.randint(0, 200)} 1", f"b origin {vector(r)}", "b noorigin", f"b limit {r.randint(0, size * 8)}",
                    f"b size {r.randint(0, size * 9)}", f"b shrink {wide} {direction(r)}"]))
        if r.random() < 0.3:
            fields = [r.choice(fields) for _ in fields] if fields else []
        out.append(r.choice(["b go 0 0", "b go 0 0", "b read"]))
        for f in fields:
            out.append(f)
            if r.random() < 0.05:
                out.append(r.choice([f"b skip {r.randint(0, 40)}", "b write", "b read", "b forget", f"b go {r.randint(0, 99)} 0"]))
        if r.random() < 0.3:
            out.append(r.choice([f"b open {some_bytes(r, 60)}", f"b data {some_bytes(r, 60)}", "b clear"]))
            for _ in range(8):
                out.append(r.choice([f"b take {r.randint(1, 32)}", f"b takes {r.randint(0, 200)}", f"b getdir {r.randint(2, 32)}", f"b getturn {r.randint(2, 32)}", f"b getturn3 {r.randint(2, 32)}"]))
    return out


def input_line(r):
    mapped = r.getrandbits(64) if r.random() < 0.7 else (1 << 64) - 1
    values = []
    for i in r.sample(range(64), r.randint(0, 64)):
        v = r.uniform(-1.2, 1.2) if i < 6 else r.choice([0.0, 1.0, 0.5, 0.51, 1.0])
        if r.random() < 0.02:
            v = r.choice([400.0, -400.0, 327.67, 1e20, -1e20])
        values.append(f"{i} {bits_of(v)}")
    return f"a input {mapped:x} {r.randrange(256)} {len(values)} {' '.join(values)}".rstrip()


def action_script(r, lines):
    out = []
    index = 0
    while len(out) < lines:
        if not out or r.random() < 0.05:
            # A damaged message can bring an index that every later action stays below.
            out.append("a new")
            index = r.choice([0, 0, 0, r.randint(-(1 << 30), 1 << 30)])
        for _ in range(r.randint(1, 3)):
            index += 1 if r.random() < 0.99 else r.randint(-9, 9)
            out += [input_line(r), f"a set {index}", "a add"]
        out.append("a get")
        if r.random() < 0.3:
            out.append(f"a behind {r.randint(0, 600)}")
        if r.random() < 0.1:
            out.append(f"a player {r.choice([0, 1, 1, 1])}")
        size = r.choice([8, 40, 60, 60, 200, 200, 200])
        out.append(f"b start {size} {r.choice([0, size * 8, size * 8 - 3])}")
        out.append(r.choice(["a write 0"] * 5 + [f"a write {r.randint(1, 600)}", "a send"]))
        kind = r.random()
        if kind < 0.3:
            for _ in range(r.randint(1, 4)):
                out += [f"b back {r.randint(0, 300)} 1", f"b put {r.getrandbits(32)} {r.randint(1, 8)}", "b return"]
        elif kind < 0.4:
            out.append(f"b size {r.randint(0, 300)}")
        elif kind < 0.5:
            out.append(f"b open {some_bytes(r, 60)}")
        out.append("b go 0 0")
        out.append(r.choice(["a read", "a read", "a read", "a take"]))
        if r.random() < 0.1:
            out += [r.choice(["b go 0 0", "b read"]), "a read"]
    return out


def memory_script(r, lines):
    out = []
    while len(out) < lines:
        out.append("m new")
        if r.random() < 0.5:
            out.append(f"m room {r.randint(0, 300)}")
        # C++ goes outside its memory when room is made under what is there, and when it reads or writes
        # after a seek behind the end; scripts leave those out.
        for _ in range(r.randint(5, 60)):
            wide = r.choice([1, 2, 4, 8])
            words = r.randbytes(r.randint(0, 30)).hex() or "-"
            out.append(r.choice([
                f"m write {some_bytes(r, 80)}", f"m read {r.randint(0, 60)}", f"m skip {r.randint(0, 40)}",
                f"m seek {r.randrange(2)} {r.randint(-60, 60)}", f"m seek 0 {r.randint(0, 60)}", "m seek 0 0",
                f"m seek 2 {r.randint(0, 9)}", f"m seek 2 {r.randint(-60, 0)}\nm skip {r.randint(0, 9)}\nm seek 0 0",
                f"m number {wide} {r.getrandbits(8 * wide):x}", f"m getnumber {wide}", f"m text {words}", "m gettext",
                f"m size {r.randint(0, 200)}", f"m limit {r.randint(100, 900)}", "m clear"]))
        plain = bytes(r.choice(b"abcdefgh \n") for _ in range(r.randint(0, 3000)))
        out.append(f"m pack {plain.hex() or '-'}")
        packed = bytearray(zlib.compress(plain, r.choice([1, 3, 9])))
        if r.random() < 0.5:
            hurt(r, packed)
        out.append(f"m unpack {bytes(packed).hex() or '-'}")
    return "\n".join(out).split("\n")


def hurt(r, b):
    """Damages a message in place."""
    kind = r.randrange(5)
    if kind < 2 and b:
        for _ in range(r.randint(1, 6)):
            b[r.randrange(len(b))] ^= 1 << r.randrange(8)
    elif kind == 2:
        del b[r.randint(0, len(b)):]
    elif kind == 3:
        b += r.randbytes(r.randint(1, 40))
    else:
        b[:] = r.randbytes(r.randint(1, 80))


class Server:
    """Sends the client's script what a server would, and keeps its counters nearly right."""

    def __init__(self, r, lines, damage):
        self.r, self.lines, self.damage, self.damaged = r, lines, damage, 0
        self.out = ["a player 1"]
        self.index = 0
        self.last = []

    def start(self):
        r = self.r
        self.now_us = 0
        self.next, self.queued, self.sent, self.heard = 1, 0, 0, 0
        self.came = 0
        self.id = r.randint(1, 255)

    def time(self, us):
        self.now_us += us
        self.out.append(f"c time {us}")

    def deliver(self, message, port=SERVER):
        r = self.r
        b = bytearray(message.bytes() if isinstance(message, Bits) else message)
        if r.random() < self.damage:
            self.damaged += 1
            if r.random() < 0.3 and self.last:
                b = bytearray(r.choice(self.last))
            else:
                hurt(r, b)
        if r.random() < 0.02:
            return
        self.last = (self.last + [bytes(b)])[-20:]
        self.out.append(f"c in {port} {bytes(b[:1472]).hex() or '-'}")

    def head(self, kind):
        return Bits().put(kind, 4).put(self.id, 8)

    def counts(self, m, number):
        r = self.r
        # Confirm up to a random packet among those sent; one in thirty got lost.
        if self.sent > self.heard and r.random() < 0.9:
            to = r.randint(self.heard, min(self.sent, self.heard + 31))
            for _ in range(to - self.heard):
                self.came = (self.came << 1 | (r.random() < 0.97)) & 0xFFFFFFFF
            self.heard = to
        return m.put(number, 6).put(self.heard, 6).put(self.came, 32)

    def accept(self):
        return self.head(2).put(self.id, 8).put(self.r.getrandbits(24), 32).put(self.r.random() < 0.1, 1)

    def ping(self):
        m = self.counts(self.head(7), self.next - 1)
        return m.put(self.next > 1, 1).put(self.r.getrandbits(24), 32)

    def pong(self):
        r = self.r
        trip = r.choice([r.randint(0, 200)] * 9 + [r.randint(0, 2000)])
        m = self.counts(self.head(8), self.next - 1)
        return m.put(self.next > 1, 1).put(self.now_us // 1000 - trip, 32).put(self.now_us // 1000 + 5000 + r.randint(-30, 30), 32)

    def data(self):
        r = self.r
        size = r.choice([0, 1, 1400, 1463] + [r.randint(1, 300)] * 12)
        m = self.counts(self.head(15), self.next).put(size, 16).put(int.from_bytes(r.randbytes(size), "little"), size * 8)
        self.next += 1 if r.random() < 0.97 else r.randint(2, 40)
        return m

    def goodbye(self):
        words = b"made-up words"
        return self.head(5).put(self.r.choice([0, 13, 29, 44]), 32).put(len(words), 16).put(int.from_bytes(words, "little"), 8 * len(words))

    def join(self):
        r, out = self.r, self.out
        out.append("c new")
        if r.random() < 0.5:
            out += ["c newsender", f"c speed {r.randint(0, 6)}"]
        wait = r.choice([300, 3000])
        password = r.choice(["-", "-", "secret", "p" * 31, "p" * 32])
        connect = f"c connect {wait} {VERSION} {password} {r.choice(['-', 'abc', 'abcdef'])}"
        out.append(connect)
        kind = r.random()
        for _ in range(r.randint(0, 4)):
            self.time(r.randint(0, 40000))
            out.append(connect)
        if kind < 0.05:
            for _ in range(8):
                self.time(wait * 1000 // 2)
                out.append(connect)
            return
        if kind < 0.12:
            m = self.head(3).put(r.choice([2, 17, 22, 23, 36]), 32)
            if r.random() < 0.5:
                m.put(1, 1).put(int.from_bytes(b"mods/other".ljust(32, b"\0"), "little"), 256)
            else:
                m.put(0, 1)
            self.deliver(m)
        else:
            self.deliver(self.accept(), r.choice([SERVER, SERVER, SERVER + 1]))
        # Asking again once joined starts over; the game never does.
        out.append(connect)
        if r.random() < 0.05:
            out.append(connect)

    def session(self):
        r, out = self.r, self.out
        self.start()
        self.join()
        busy = r.random() < 0.15
        if r.random() < 0.3:
            # Enough quick answers to our pings for the clock to be set by them.
            for _ in range(40):
                self.time(r.randint(1000, 60000))
                self.deliver(self.pong())
                out.append("c pump")
        if r.random() < 0.3:
            # A server silent for long enough that our next ping is due, in steps that show when it goes out.
            for _ in range(70):
                self.time(50000)
                out.append("c update")
        for _ in range(r.randint(20, 400)):
            k = r.random()
            if k < 0.2:
                self.time(r.choice([r.randint(0, 50000)] * 20 + [r.randint(0, 900000)] * 3 + [11000000]) if r.random() < 0.9 else 5000)
            elif k < 0.45:
                for _ in range(300 if busy and r.random() < 0.05 else r.randint(1, 4)):
                    self.deliver(r.choice([self.data] * 5 + [self.ping, self.pong, self.pong])())
            elif k < 0.6:
                out.append(r.choice(["c pump", "c pump", "c update"]))
            elif k < 0.75:
                out += ["c receive"] * r.randint(1, 6)
            elif k < 0.8:
                out.append(f"c queue {some_bytes(r, r.choice([40, 300, 1458, 1470]))}")
                self.queued += 1
            elif k < 0.85:
                out.append("c send")
                self.sent = max(self.sent, min(self.queued, self.heard + 30))
            elif k < 0.95:
                self.index += 1
                out += [input_line(r), f"a set {self.index}", "a add"]
                out.append(f"c step {r.randrange(3)} {bits_of(r.choice([0.01, 0.02, 0.05, 0.3]))}")
                self.queued += 1
                self.sent = max(self.sent, min(self.queued, self.heard + 30))
            else:
                out.append(r.choice(["c traffic", "c traffic", "c delivery", f"c speed {r.randint(0, 6)}",
                                     f"c measure {r.choice([0, 1, 1])}", f"c sendfails {r.choice([0, 0, 0, 1])}"]))
                if out[-1] == "c sendfails 1":
                    out += ["c send", "c pump", "c sendfails 0"]
            if r.random() < 0.004:
                self.deliver(r.choice([self.goodbye, self.accept])())
            if r.random() < 0.004:
                self.deliver(b"\xff\xff\xff\xffPB_" + r.randbytes(5))
        if r.random() < 0.5:
            out.append("c close 13")

    def script(self):
        while len(self.out) < self.lines:
            self.session()
        return self.out


FIELDS = {
    "stream": "size limit read_at write_at high error code saved.position saved.mode mode can_reset has_origin room x y z bytes".split(),
}
CLIENT = ("stage id peer next remote arrived seen local sent answered received kept bytes_sent bytes_received lost_in lost_out "
          "stalls heard_ms pinged_ms ping least_ping ping_sum pings most_ping measure sampled_ms sample answers answers#").split()


def name(line, k, fields):
    """Which field number `k` is, counted from the end where the parts are fixed."""
    from_end = fields - k
    if line[0] == "b" or line[0] == "a":
        if from_end <= 17:
            return "stream." + FIELDS["stream"][17 - from_end]
    if line[0] == "c":
        rings = (line[2] % 256 == 0) + (line[2] % 32 == 0)
        first = fields - (17 + 10 + 28 + 8 + rings + len(CLIENT))
        if from_end <= 17:
            return "sender.stream." + FIELDS["stream"][17 - from_end]
        if first <= k < first + len(CLIENT):
            return "link." + CLIENT[k - first]
    return f"field {k} of {fields}"


def play(program, script):
    p = subprocess.run(program, input="\n".join(script) + "\n", capture_output=True, text=True)
    return p.returncode, p.stdout.split("\n")[:-1], p.stderr


def one(job):
    oracle, net, part, seed, lines, work = job
    r = random.Random(f"{part} {seed}")
    damaged = 0
    if part in ("client", "damage"):
        s = Server(r, lines, 0.6 if part == "damage" else 0.0)
        script = s.script()
        damaged = s.damaged
    else:
        script = {"bits": bit_script, "actions": action_script, "memory": memory_script}[part](r, lines)
    (work / f"{part}-{seed}.txt").write_text("\n".join(script) + "\n")
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        theirs, ours = pool.map(lambda p: play(p, script), ([oracle], [net, "script"]))
    fields = differ = beyond = 0
    first = ""
    for i, (a, b) in enumerate(zip(theirs[1], ours[1])):
        x, y = a.split(" "), b.split(" ")
        beyond += "beyond" in x
        fields += len(x)
        if x == y:
            continue
        wrong = [k for k in range(max(len(x), len(y))) if x[k:k + 1] != y[k:k + 1]]
        differ += len(wrong)
        if not first:
            line = script[i].split(" ") + ["", ""]
            line[2] = i + 1
            say = [f"{name(line, k, len(x))}: C++ {''.join(x[k:k + 1])} Blood {''.join(y[k:k + 1])}" for k in wrong[:6]]
            first = f"line {i + 1} `{script[i][:90]}`: " + "; ".join(say)
    for who, (code, out, said) in (("C++", theirs), ("Blood", ours)):
        if code or len(out) != len(script):
            differ += 1
            first = first or f"{who} stopped with {code} after {len(out)} of {len(script)} lines: {said.strip()[-300:]}"
    return part, seed, len(script), fields, differ, damaged, beyond, first


def main():
    a = argparse.ArgumentParser()
    a.add_argument("oracle")
    a.add_argument("net")
    a.add_argument("--seeds", type=int, default=8)
    a.add_argument("--first", type=int, default=1)
    a.add_argument("--lines", type=int, default=6000)
    a.add_argument("--parts", default="bits,actions,memory,client,damage")
    a.add_argument("--jobs", type=int, default=4)
    a.add_argument("--work", type=pathlib.Path, default=pathlib.Path("."))
    a = a.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    jobs = [(a.oracle, a.net, part, seed, a.lines, a.work)
            for part in a.parts.split(",") for seed in range(a.first, a.first + a.seeds)]
    total = {}
    with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
        for part, seed, lines, fields, differ, damaged, beyond, first in pool.map(one, jobs):
            t = total.setdefault(part, [0] * 5)
            for i, v in enumerate((lines, fields, differ, damaged, beyond)):
                t[i] += v
            if first:
                print(f"{part} {seed}: {first}")
    for part, (lines, fields, differ, damaged, beyond) in total.items():
        more = f", {damaged} messages damaged, {beyond} refused for a length past their end" if part == "damage" else ""
        print(f"{part}: {lines} calls, {fields} fields compared, {differ} differ{more}")
    return any(t[2] for t in total.values())


if __name__ == "__main__":
    sys.exit(main())
