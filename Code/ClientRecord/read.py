#!/usr/bin/env python3
"""Reads a recording of the C++ client. README.md in this folder describes the file.

    read.py check FILE                 reads the file to its end and says what it holds
    read.py compare FILE OTHER         names the first differences by tick and field
    read.py packets FILE TAPPED        compares the packets with the datagrams play.py took from the network
    read.py show FILE --tick N         prints everything the client held at a tick, as JSON

check and packets end with status 1 when something is wrong, compare when the files differ.
Other programs import this file: ticks() gives what the file says, states() what the client held.
"""
import argparse
import itertools
import json
import struct
import sys
import zlib

MAGIC, VERSION = b"BF2CLIEN", 1
NOBODY, NO_NAME = 0xFFFFFFFF, 0xFFFF
GROUPS = ("names", "received", "actions", "sent", "objects", "own", "weapons", "players", "squads", "round",
          "effects", "sounds", "display", "frames")
KINDS = ("soldier", "vehicle", "part", "projectile", "other")
DATA_PACKET, HEADER_BYTES = 15, 9


class Damaged(Exception):
    pass


class Record:
    """A row of named fields. In a layout "name:N" is an index into the names and "text" a length and bytes."""

    def __init__(self, layout):
        self.fields, code = [], "<"
        for item in layout.split():
            name, kind = item.split(":")
            code += kind.replace("N", "H")
            count = int(kind[:-1]) if len(kind) > 1 else 1
            self.fields += [(name, kind) if count == 1 else (f"{name}[{i}]", kind[-1]) for i in range(count)]
        self.struct = struct.Struct(code)

    def read(self, cursor, names):
        values = self.struct.unpack_from(cursor.data, cursor.take(self.struct.size))
        return {name: names[value] if kind == "N" and value != NO_NAME else value
                for (name, kind), value in zip(self.fields, values)}


PLACE = "place:12f"
ACTION = Record("index:i axis:6h buttons_low:I buttons_high:I flag:B")
OBJECT = Record(f"kind:B network:H template:N parent:I flags:I {PLACE} speed:3f turning:3f hit_points:f state:B")
OWN = Record("player:I soldier:I vehicle:I seat:i weapon:3I item:i stamina:f first_person:B opening_angle:f")
WEAPON = Record("network:H template:N parent:I rounds:i magazines:i flags:B fire_at_tick:i heat:f deviation:f zoom:i")
PLAYER = Record("name:N team:B squad:B flags:H kit:i spawn_group:i spawn_at_tick:I ping:I soldier:I vehicle:I "
                "score:i counts:6i rank:i")
SQUAD = Record("locked:B leader:i spawn_group:i")
ROUND = Record("status:B begin:B next_change:f winner:B victory:B tickets:2i flags:B")
FLAG = Record("id:I team:B state:B counter:f")
EFFECT = Record(f"object:I template:N parent:I {PLACE}")
SOUND = Record("file:N sample:i placed:B place:3f")
FRAME = Record(f"microseconds:I {PLACE} opening_angle:f aspect:f near:f far:f listed:B")
DRAWN = Record(f"object:I network:H template:N {PLACE}")


class Cursor:
    def __init__(self, data):
        self.data, self.at = data, 0

    def take(self, size):
        start = self.at
        if start + size > len(self.data):
            raise Damaged("ends early")
        self.at = start + size
        return start

    def number(self, code):
        size = struct.calcsize(code)
        return struct.unpack_from("<" + code, self.data, self.take(size))[0]

    def block(self):
        size = self.number("H")
        start = self.take(size)
        return self.data[start:start + size]


def rows(cursor, names, record, extra=None):
    out = []
    for _ in range(cursor.number("I")):
        row = record.read(cursor, names)
        if extra:
            extra(row)
        out.append(row)
    return out


def display_value(cursor):
    kind = cursor.number("B")
    if kind == 0:
        return bool(cursor.number("B"))
    if kind in (1, 2):
        return cursor.number("if"[kind - 1])
    if kind == 3:
        return cursor.block().decode("latin-1")
    if kind == 4:
        return cursor.block().decode("utf-32-le", "replace")
    raise Damaged(f"a display variable of unknown type {kind}")


def changes(cursor, read, name=None):
    changed = {}
    for _ in range(cursor.number("I")):
        key = cursor.number("I")
        changed[name(key) if name else key] = read()
    gone = [cursor.number("I") for _ in range(cursor.number("I"))]
    return changed, [name(key) if name else key for key in gone]


def parse(group, data, names):
    cursor = Cursor(data)
    if group == "names":
        value = [cursor.block().decode("latin-1") for _ in range(cursor.number("H"))]
        names += value
    elif group in ("received", "sent"):
        value = [cursor.block() for _ in range(cursor.number("I"))]
    elif group in ("actions", "effects", "sounds"):
        value = rows(cursor, names, {"actions": ACTION, "effects": EFFECT, "sounds": SOUND}[group])
    elif group in ("objects", "weapons", "players"):
        record = {"objects": OBJECT, "weapons": WEAPON, "players": PLAYER}[group]
        value = changes(cursor, lambda: record.read(cursor, names))
    elif group == "squads":
        value = changes(cursor, lambda: {"name": cursor.block().decode("latin-1"), **SQUAD.read(cursor, names)})
    elif group == "display":
        value = changes(cursor, lambda: display_value(cursor), lambda key: names[key])
    elif group == "own":
        value = OWN.read(cursor, names) if data else None
    elif group == "round":
        value = ROUND.read(cursor, names) if data else None
        if value:
            value["flags"] = [FLAG.read(cursor, names) for _ in range(value["flags"])]
    else:
        def drawn(frame):
            frame["drawn"] = rows(cursor, names, DRAWN) if frame["listed"] else None
        value = rows(cursor, names, FRAME, drawn)
    if cursor.at != len(data):
        raise Damaged(f"{len(data) - cursor.at} bytes are left over")
    return value


def ticks(path, strict=True):
    """Yields each tick as a dictionary: tick, steps and every group by its name.

    objects, weapons, players, squads and display are pairs: what changed since the tick before, and
    the ids that are gone. With strict off a wrong checksum is let through, so that a comparison can
    still name the field."""
    with open(path, "rb") as file:
        if file.read(8) != MAGIC:
            raise Damaged("this is not a recording of the client")
        version = file.read(2)
        if version != struct.pack("<H", VERSION):
            raise Damaged(f"version {int.from_bytes(version, 'little')} is not {VERSION}")
        names, last = [], "the start"
        while (head := file.read(4)) != b"\0\0\0\0":
            size = int.from_bytes(head, "little")
            data = file.read(size)
            if len(head) < 4 or len(data) < size:
                raise Damaged(f"after {last}: the file ends without its end mark")
            if size < 9:
                raise Damaged(f"after {last}: a tick of {size} bytes")
            cursor = Cursor(data)
            out = {"tick": cursor.number("I"), "steps": cursor.number("B")}
            if cursor.number("I") != zlib.crc32(data[:5]) and strict:
                raise Damaged(f"after {last}: the checksum of the tick number is wrong")
            last = f"tick {out['tick']}"
            for number, group in enumerate(GROUPS):
                try:
                    if cursor.number("B") != number:
                        raise Damaged("another group stands in its place")
                    length = cursor.number("I")
                    start = cursor.take(length)
                    content = data[start:start + length]
                    if cursor.number("I") != zlib.crc32(content) and strict:
                        raise Damaged("the checksum is wrong")
                    out[group] = parse(group, content, names)
                except (Damaged, IndexError, struct.error) as wrong:
                    raise Damaged(f"{last}, {group}: {wrong}") from None
            if cursor.at != size:
                raise Damaged(f"{last}: {size - cursor.at} bytes are left over")
            yield out
        if file.read(1):
            raise Damaged(f"after {last}: something follows the end mark")


def states(path):
    """Like ticks(), with objects, weapons, players, squads and display as everything the client held."""
    held = {group: {} for group in ("objects", "weapons", "players", "squads", "display")}
    for tick in ticks(path):
        for group, all_of_them in held.items():
            changed, gone = tick[group]
            all_of_them.update(changed)
            for key in gone:
                all_of_them.pop(key, None)
        yield {**tick, **held}


def differences(name, a, b):
    """Yields (field, value, other value), floats by their bits so that nothing is rounded away."""
    if isinstance(a, dict) and isinstance(b, dict):
        for key in [*a, *(key for key in b if key not in a)]:
            yield from differences(f"{name} {key}", a.get(key), b.get(key))
    elif isinstance(a, (list, tuple)) and isinstance(b, (list, tuple)):
        if len(a) != len(b):
            yield f"{name} count", len(a), len(b)
        for index, (one, other) in enumerate(zip(a, b)):
            yield from differences(f"{name} {index}", one, other)
    elif isinstance(a, bytes) and isinstance(b, bytes) and a != b:
        at = next((i for i, (one, other) in enumerate(zip(a, b)) if one != other), min(len(a), len(b)))
        yield f"{name} byte {at}", a[at:at + 1].hex() or "end", b[at:at + 1].hex() or "end"
    elif isinstance(a, float) and isinstance(b, float):
        if struct.pack("<d", a) != struct.pack("<d", b):
            yield name, a, b
    elif a != b:
        yield name, a, b


def compare(path, other, limit):
    found = 0
    for one, two in itertools.zip_longest(ticks(path, False), ticks(other, False)):
        if one is None or two is None:
            print(f"after tick {(one or two)['tick']}: only {path if one else other} goes on")
            return found + 1
        for group in ("tick", "steps", *GROUPS):
            for field, value, changed in differences(group, one[group], two[group]):
                print(f"tick {one['tick']}: {field}: {value} != {changed}")
                found += 1
                if found == limit:
                    print("more is not shown")
                    return found
    print("no difference" if not found else f"{found} differences")
    return found


def check(path):
    counts = dict.fromkeys(GROUPS, 0)
    kinds, first, last, listed, moments = set(), None, None, 0, []
    total = rounds = 0
    status = None
    for tick in ticks(path):
        total += 1
        first = tick["tick"] if first is None else first
        last = tick["tick"]
        for group in GROUPS:
            value = tick[group]
            counts[group] += len(value[0]) if isinstance(value, tuple) else 1 if isinstance(value, dict) else len(value or ())
        kinds.update(KINDS[row["kind"]] for row in tick["objects"][0].values())
        listed += sum(frame["listed"] for frame in tick["frames"])
        moments += [frame["microseconds"] for frame in tick["frames"]]
        if tick["round"]:
            rounds += status not in (None, 1) and tick["round"]["status"] == 1
            status = tick["round"]["status"]
    print(f"{total} ticks, {first} to {last}; every group read and every checksum right")
    print("  " + ", ".join(f"{group} {count}" for group, count in counts.items()))
    print(f"  kinds of objects: {', '.join(sorted(kinds))}; frames with a list of drawn things: {listed}; "
          f"rounds started while recording: {rounds}")
    if len(moments) > 1:
        # The clock is a u32 of microseconds, so it starts again after 71 minutes.
        seconds = sum((b - a) & 0xFFFFFFFF for a, b in zip(moments, moments[1:])) / 1e6
        print(f"  {(len(moments) - 1) / seconds:.1f} frames a second over {seconds:.0f} s")


def tapped(path):
    """Yields (from the server, datagram) as play.py wrote them."""
    data = open(path, "rb").read()
    at = 0
    while at < len(data):
        source, size = struct.unpack_from("<BH", data, at)
        yield bool(source), data[at + 3:at + 3 + size]
        at += 3 + size


def packets(path, tap):
    """Every recorded payload has to be the payload of a datagram, in the order they passed."""
    passed = {True: [], False: []}
    for from_server, packet in tapped(tap):
        if packet and packet[0] & 15 == DATA_PACKET:
            passed[from_server].append(packet[HEADER_BYTES:])
    at, same, size = dict.fromkeys(passed, 0), dict.fromkeys(passed, 0), dict.fromkeys(passed, 0)
    wrong = 0
    for tick in ticks(path):
        for group, side in (("received", True), ("sent", False)):
            for number, payload in enumerate(tick[group]):
                found = next((i for i in range(at[side], len(passed[side])) if passed[side][i] == payload), None)
                if found is None:
                    wrong += 1
                    if wrong <= 10:
                        print(f"tick {tick['tick']}: {group} {number}: no such datagram passed")
                    continue
                at[side] = found + 1
                same[side] += 1
                size[side] += len(payload)
    for group, side in (("received", True), ("sent", False)):
        print(f"{group}: {same[side]} packets, {size[side]} bytes, equal the datagrams on the network; "
              f"{len(passed[side]) - same[side]} of its {len(passed[side])} data datagrams are not in the recording")
    return wrong


def show(path, number):
    for state in states(path):
        if state["tick"] >= number:
            json.dump(state, sys.stdout, indent=1, default=lambda value: value.hex())
            print()
            return
    raise Damaged(f"the recording ends before tick {number}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("check", "compare", "packets", "show"))
    parser.add_argument("file")
    parser.add_argument("other", nargs="?")
    parser.add_argument("--tick", type=int, default=0)
    parser.add_argument("--limit", type=int, default=20, help="how many differences to print")
    options = parser.parse_args()
    if options.command in ("compare", "packets") and not options.other:
        parser.error(f"{options.command} needs a second file")
    try:
        if options.command == "check":
            return check(options.file)
        if options.command == "show":
            return show(options.file, options.tick)
        wrong = compare(options.file, options.other, options.limit) if options.command == "compare" \
            else packets(options.file, options.other)
        return 1 if wrong else 0
    except Damaged as damaged:
        print(f"{options.file}: {damaged}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
