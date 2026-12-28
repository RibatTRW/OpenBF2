"""Reads, writes and compares recordings of the C++ client (BF2CLIEN, version 1).

The byte layout follows Code/ClientRecord/Format.h and its README: little-endian, no padding, every
tick and every group carrying a CRC-32. A Blood replay produces the same layout from the same received
packets and actions, so complete.py can compare the two recordings tick by tick. make_recording() writes
made-up recordings for the check's own tests; no recording of a real game session is kept here.
"""
import pathlib
import struct
import zlib

MAGIC = b"BF2CLIEN"
VERSION = 1
NOBODY = 0xFFFFFFFF
NO_NAME = 0xFFFF
GROUPS = ("names", "received", "actions", "sent", "objects", "own", "weapons", "players", "squads",
          "round", "effects", "sounds", "display", "frames")
KINDS = ("soldier", "vehicle", "part", "projectile", "other")


class Damaged(Exception):
    """The file is not a whole recording: cut short, wrong version, wrong checksum or bad layout."""


class WideText(str):
    """A display text stored as UTF-32 code units (display type 4) rather than latin-1 bytes."""


class Record:
    """One fixed-layout row. "name:N" is an index into the file's names; "text" is a length and bytes."""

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
    the ids that are gone. With strict off a wrong checksum is let through, so a comparison can still
    name the field."""
    with open(path, "rb") as file:
        if file.read(8) != MAGIC:
            raise Damaged("this is not a recording of the client")
        version = file.read(2)
        if version != struct.pack("<H", VERSION):
            raise Damaged(f"version {int.from_bytes(version, 'little')} is not {VERSION}")
        names, last = [], "the start"
        while (head := file.read(4)) != b"\0\0\0\0":
            if len(head) < 4:
                raise Damaged(f"after {last}: the file ends without its end mark")
            size = int.from_bytes(head, "little")
            data = file.read(size)
            if len(data) < size:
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
    """Yields (field, value, other value); floats by their bits so nothing is rounded away."""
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


class Comparison:
    """Differences between two clients' recordings, keeping the first few with their tick and field."""

    def __init__(self, limit=20):
        self.limit = limit
        self.count = 0
        self.cases = 0
        self.truncated = False
        self.first_tick = None
        self.samples = []

    def add(self, tick, field, value, other):
        self.count += 1
        if self.first_tick is None:
            self.first_tick = tick
        if len(self.samples) < self.limit:
            self.samples.append((tick, field, value, other))
        elif not self.truncated:
            self.truncated = True
        return len(self.samples) < self.limit

    def add_all(self, tick, prefix, a, b):
        for field, value, other in differences(prefix, a, b):
            self.add(tick, field, value, other)
            if self.truncated:
                return False
        return True


def _camera(tick):
    """The camera at the end of a tick: the last frame's place and opening angle, without wall-clock time."""
    if not tick["frames"]:
        return None
    frame = tick["frames"][-1]
    return {key: value for key, value in frame.items() if key not in ("microseconds", "listed", "drawn")}


def replay_differences(cpp_path, blood_path, limit=20):
    """Compares the values each client changes or holds on every tick, and the camera at the end of each tick."""
    found = Comparison(limit)
    one, other = ticks(cpp_path), ticks(blood_path)
    missing = object()
    while True:
        a, b = next(one, missing), next(other, missing)
        if a is missing and b is missing:
            break
        if a is missing or b is missing:
            which = "the C++ recording" if b is missing else "the Blood recording"
            kept = b if a is missing else a
            found.add(kept["tick"], "ticks", f"{which} ends", "the other goes on")
            break
        if a["tick"] != b["tick"]:
            found.add(a["tick"], "tick", a["tick"], b["tick"])
            break
        found.cases += 1
        for group in ("objects", "own", "weapons", "players", "squads", "round", "effects", "sounds", "display"):
            if not found.add_all(a["tick"], group, a[group], b[group]):
                return found
        if not found.add_all(a["tick"], "camera", _camera(a), _camera(b)):
            return found
    return found


def sent_differences(cpp_path, blood_path, limit=20):
    """Compares the actions given to each client and the bytes each client sent on every tick."""
    found = Comparison(limit)
    one, other = ticks(cpp_path), ticks(blood_path)
    missing = object()
    while True:
        a, b = next(one, missing), next(other, missing)
        if a is missing and b is missing:
            break
        if a is missing or b is missing:
            which = "the C++ recording" if b is missing else "the Blood recording"
            kept = b if a is missing else a
            found.add(kept["tick"], "ticks", f"{which} ends", "the other goes on")
            break
        if a["tick"] != b["tick"]:
            found.add(a["tick"], "tick", a["tick"], b["tick"])
            break
        found.cases += 1
        for group in ("actions", "sent"):
            if not found.add_all(a["tick"], group, a[group], b[group]):
                return found
    return found


def drawn_differences(cpp_path, blood_path, limit=20):
    """Compares what drew at every listed frame. Returns (comparison, listed frames on each side)."""
    found = Comparison(limit)
    one, other = ticks(cpp_path), ticks(blood_path)
    missing = object()
    listed = [0, 0]
    while True:
        a, b = next(one, missing), next(other, missing)
        if a is missing and b is missing:
            break
        if a is missing or b is missing:
            which = "the C++ recording" if b is missing else "the Blood recording"
            kept = b if a is missing else a
            found.add(kept["tick"], "ticks", f"{which} ends", "the other goes on")
            break
        if a["tick"] != b["tick"]:
            found.add(a["tick"], "tick", a["tick"], b["tick"])
            break
        found.cases += 1
        lists = []
        for tick in (a, b):
            chosen = [frame["drawn"] or [] for frame in tick["frames"] if frame["listed"]]
            listed[0 if tick is a else 1] += len(chosen)
            lists.append(chosen)
        if not found.add_all(a["tick"], "drawn", lists[0], lists[1]):
            return found, listed[0], listed[1]
    return found, listed[0], listed[1]


# Writing made-up recordings for the check's own tests.

def _u32(value):
    return struct.pack("<I", value & 0xFFFFFFFF)


def _i32(value):
    return struct.pack("<i", value)


def _f32(value):
    return struct.pack("<f", value)


def _text(text):
    data = text.encode("latin-1") if isinstance(text, str) else text
    data = data[:0xFFFF]
    return struct.pack("<H", len(data)) + data


def _get(row, name, count=None):
    if count is None:
        return row[name]
    if isinstance(row.get(name), (list, tuple)):
        return row[name]
    return [row[f"{name}[{i}]"] for i in range(count)]


class Writer:
    def __init__(self):
        self.names = []
        self.index = {}

    def name(self, value):
        if value == NO_NAME or isinstance(value, int):
            return NO_NAME if value == NO_NAME else value
        if value not in self.index:
            if len(self.names) >= NO_NAME:
                return NO_NAME
            self.index[value] = len(self.names)
            self.names.append(value)
        return self.index[value]

    def collect(self, ticks):
        for tick in ticks:
            for group, layout in (("objects", OBJECT), ("weapons", WEAPON), ("players", PLAYER)):
                changed, _ = _changes_of(tick, group)
                for row in changed.values():
                    if layout is OBJECT:
                        self.name(row.get("template", NO_NAME))
                    elif layout is WEAPON:
                        self.name(row.get("template", NO_NAME))
                    else:
                        self.name(row.get("name", NO_NAME))
            for effect in tick.get("effects", []):
                self.name(effect.get("template", NO_NAME))
            for sound in tick.get("sounds", []):
                self.name(sound.get("file", NO_NAME))
            for frame in tick.get("frames", []):
                for item in frame.get("drawn") or []:
                    self.name(item.get("template", NO_NAME))
            changed, _ = _changes_of(tick, "display")
            for key in changed:
                if isinstance(key, str):
                    self.name(key)

    def row_object(self, row):
        return (struct.pack("<B", row["kind"]) + struct.pack("<H", row["network"]) +
                struct.pack("<H", self.name(row["template"])) + _u32(row["parent"]) + _u32(row["flags"]) +
                b"".join(_f32(v) for v in _get(row, "place", 12)) +
                b"".join(_f32(v) for v in _get(row, "speed", 3)) +
                b"".join(_f32(v) for v in _get(row, "turning", 3)) +
                _f32(row["hit_points"]) + struct.pack("<B", row["state"]))

    def row_own(self, row):
        return (_u32(row["player"]) + _u32(row["soldier"]) + _u32(row["vehicle"]) + _i32(row["seat"]) +
                b"".join(_u32(v) for v in _get(row, "weapon", 3)) + _i32(row["item"]) +
                _f32(row["stamina"]) + struct.pack("<B", row["first_person"]) + _f32(row["opening_angle"]))

    def row_weapon(self, row):
        return (struct.pack("<H", row["network"]) + struct.pack("<H", self.name(row["template"])) +
                _u32(row["parent"]) + _i32(row["rounds"]) + _i32(row["magazines"]) +
                struct.pack("<B", row["flags"]) + _i32(row["fire_at_tick"]) +
                _f32(row["heat"]) + _f32(row["deviation"]) + _i32(row["zoom"]))

    def row_player(self, row):
        return (struct.pack("<H", self.name(row["name"])) + struct.pack("<B", row["team"]) +
                struct.pack("<B", row["squad"]) + struct.pack("<H", row["flags"]) +
                _i32(row["kit"]) + _i32(row["spawn_group"]) + _u32(row["spawn_at_tick"]) +
                _u32(row["ping"]) + _u32(row["soldier"]) + _u32(row["vehicle"]) + _i32(row["score"]) +
                b"".join(_i32(v) for v in _get(row, "counts", 6)) + _i32(row["rank"]))

    def row_squad(self, row):
        return (_text(row["name"]) + struct.pack("<B", row["locked"]) + _i32(row["leader"]) +
                _i32(row["spawn_group"]))

    def row_round(self, row):
        out = (struct.pack("<B", row["status"]) + struct.pack("<B", row["begin"]) +
               _f32(row["next_change"]) + struct.pack("<B", row["winner"]) +
               struct.pack("<B", row["victory"]) +
               b"".join(_i32(v) for v in _get(row, "tickets", 2)) +
               struct.pack("<B", len(row.get("flags", []))))
        for flag in row.get("flags", []):
            out += _u32(flag["id"]) + struct.pack("<B", flag["team"]) + struct.pack("<B", flag["state"]) + _f32(flag["counter"])
        return out

    def row_action(self, row):
        return (_i32(row["index"]) + b"".join(struct.pack("<h", v) for v in _get(row, "axis", 6)) +
                _u32(row["buttons_low"]) + _u32(row["buttons_high"]) + struct.pack("<B", row["flag"]))

    def row_effect(self, row):
        return (_u32(row["object"]) + struct.pack("<H", self.name(row["template"])) + _u32(row["parent"]) +
                b"".join(_f32(v) for v in _get(row, "place", 12)))

    def row_sound(self, row):
        return (struct.pack("<H", self.name(row["file"])) + _i32(row["sample"]) +
                struct.pack("<B", row["placed"]) +
                b"".join(_f32(v) for v in _get(row, "place", 3)))

    def row_drawn(self, row):
        return (_u32(row["object"]) + struct.pack("<H", row["network"]) +
                struct.pack("<H", self.name(row["template"])) +
                b"".join(_f32(v) for v in _get(row, "place", 12)))

    def row_frame(self, row):
        out = (_u32(row["microseconds"]) + b"".join(_f32(v) for v in _get(row, "place", 12)) +
               _f32(row["opening_angle"]) + _f32(row["aspect"]) + _f32(row["near"]) + _f32(row["far"]) +
               struct.pack("<B", 1 if row.get("drawn") is not None else 0))
        if row.get("drawn") is not None:
            out += _u32(len(row["drawn"])) + b"".join(self.row_drawn(item) for item in row["drawn"])
        return out

    def display(self, value):
        if isinstance(value, WideText):
            return struct.pack("<B", 4) + _text(value.encode("utf-32-le"))
        if isinstance(value, bool):
            return struct.pack("<BB", 0, 1 if value else 0)
        if isinstance(value, int):
            return struct.pack("<B", 1) + _i32(value)
        if isinstance(value, float):
            return struct.pack("<B", 2) + _f32(value)
        return struct.pack("<B", 3) + _text(value)

    def changed(self, group, value, encode):
        changed, gone = _changes_of_value(value)
        out = _u32(len(changed))
        for key, row in changed.items():
            key_value = self.name(key) if isinstance(key, str) else key
            out += _u32(key_value) + encode(row)
        out += _u32(len(gone))
        for key in gone:
            key_value = self.name(key) if isinstance(key, str) else key
            out += _u32(key_value)
        return out

    def encode_tick(self, tick, first):
        def group(data):
            return struct.pack("<B", GROUPS.index(name)) + _u32(len(data)) + data + _u32(zlib.crc32(data))

        if "names" in tick:
            new_names = tick["names"]
        else:
            new_names = self.names if first else []
        contents = {}
        contents["names"] = struct.pack("<H", len(new_names)) + b"".join(_text(n) for n in new_names)
        for name in ("received", "sent"):
            items = tick.get(name, [])
            contents[name] = _u32(len(items)) + b"".join(_text(item)[0:] for item in items)
        contents["actions"] = _u32(len(tick.get("actions", []))) + b"".join(self.row_action(r) for r in tick.get("actions", []))
        contents["effects"] = _u32(len(tick.get("effects", []))) + b"".join(self.row_effect(r) for r in tick.get("effects", []))
        contents["sounds"] = _u32(len(tick.get("sounds", []))) + b"".join(self.row_sound(r) for r in tick.get("sounds", []))
        contents["objects"] = self.changed("objects", tick.get("objects", ({}, [])), self.row_object)
        contents["weapons"] = self.changed("weapons", tick.get("weapons", ({}, [])), self.row_weapon)
        contents["players"] = self.changed("players", tick.get("players", ({}, [])), self.row_player)
        contents["squads"] = self.changed("squads", tick.get("squads", ({}, [])), self.row_squad)
        contents["display"] = self.changed("display", tick.get("display", ({}, [])), self.display)
        contents["own"] = self.row_own(tick["own"]) if tick.get("own") else b""
        contents["round"] = self.row_round(tick["round"]) if tick.get("round") else b""
        frames = tick.get("frames", [])
        contents["frames"] = _u32(len(frames)) + b"".join(self.row_frame(r) for r in frames)
        body = struct.pack("<IB", tick["tick"], tick.get("steps", 1))
        body += _u32(zlib.crc32(body))
        for name in GROUPS:
            body += group(contents[name])
        return _u32(len(body)) + body


def _changes_of(tick, group):
    return _changes_of_value(tick.get(group, ({}, [])))


def _changes_of_value(value):
    if isinstance(value, (tuple, list)) and len(value) == 2 and isinstance(value[0], dict):
        return value[0], value[1]
    return value, []


def make_recording(path, ticks):
    """Writes `ticks` in the recording layout and returns `path`.

    Each tick is a dict with `tick`, optional `steps` and any group by its name. Row fields may be
    spelled nested (place as 12 floats) or flat (place[0]..place[11]); changes groups take either a
    dict of every row that changed, or a pair (changed dict, gone keys).
    """
    writer = Writer()
    writer.collect(ticks)
    out = bytearray(MAGIC + struct.pack("<H", VERSION))
    for index, tick in enumerate(ticks):
        out += writer.encode_tick(tick, index == 0)
    out += _u32(0)
    path = pathlib.Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(out)
    return path
