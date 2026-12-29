"""Compares recordings of the C++ client and the Blood client (BF2CLIEN, version 1).

Reading and state assembly come from Code/ClientRecord/read.py: complete_record imports its states()
and differences(), and keeps only a writer for made-up recordings used by the check's own tests.
Objects and weapons are matched by network id, or by template and parent when there is no network id;
every row sharing a key is kept, so duplicate rows are compared by count and value. References to a
parent the recording does not list, own and player vehicle references, and effect or drawn local
references, use one id-free unlisted marker distinct from no reference; effect and drawn rows compare
template and place rather than internal ids. Display values keep their recorded type. A recording
without its end mark is read up to its last whole tick and its missing mark is reported. The C++
session needs ten minutes of summed steps and non-empty values before it can say same; Blood replay
recordings have no clock length requirement. make_recording() writes made-up recordings for tests; no
recording of a real game session is kept here.
"""
import importlib.util
import pathlib
import struct
import tempfile
import zlib

CHECKS = pathlib.Path(__file__).resolve().parent
REPO = CHECKS.parents[1]
_READER_PATH = REPO / "Code/ClientRecord/read.py"
_spec = importlib.util.spec_from_file_location("clientrecord_read", _READER_PATH)
if _spec is None or _spec.loader is None:
    raise ImportError(f"cannot load the recording reader at {_READER_PATH}")
read = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(read)

MAGIC, VERSION = read.MAGIC, read.VERSION
NOBODY, NO_NAME = read.NOBODY, read.NO_NAME
GROUPS = read.GROUPS
KINDS = read.KINDS
Damaged = read.Damaged
MIN_TICKS = 2
MIN_SESSION_STEPS = 600 * 30
UNLISTED = ("unlisted",)


def _typed_display_value(cursor):
    # read.py decodes display values to Python values that lose bool/int/float and text/wide-text types.
    kind = cursor.number("B")
    if kind == 0:
        return ("bool", bool(cursor.number("B")))
    if kind == 1:
        return ("int", cursor.number("i"))
    if kind == 2:
        return ("float", cursor.number("f"))
    if kind == 3:
        return ("text", cursor.block().decode("latin-1"))
    if kind == 4:
        return ("wide_text", cursor.block().decode("utf-32-le", "replace"))
    raise Damaged(f"a display variable of unknown type {kind}")


read.display_value = _typed_display_value


class WideText(str):
    """A display text stored as UTF-32 code units (display type 4) rather than latin-1 bytes."""


def _prepare(path):
    """Return (repaired_path_or_None, missing_end_mark, partial_last_tick)."""
    path = pathlib.Path(path)
    if not path.is_file():
        raise Damaged(f"no recording file {path}")
    with open(path, "rb") as file:
        header = file.read(10)
        if len(header) < 10 or header[:8] != MAGIC or header[8:10] != struct.pack("<H", VERSION):
            return None, False, False
        at = last = 10
        partial = False
        while True:
            head = file.read(4)
            if head == b"\0\0\0\0":
                return None, False, False
            if len(head) == 0:
                partial = at < path.stat().st_size
                break
            if len(head) < 4:
                partial = True
                break
            size = int.from_bytes(head, "little")
            body = file.read(size)
            if len(body) < size:
                partial = True
                break
            at += 4 + size
            last = at
    fd, temp_name = tempfile.mkstemp(prefix="complete-record-", suffix=".record")
    with open(path, "rb") as source, open(fd, "wb") as target:
        left = last
        while left:
            block = source.read(min(left, 1 << 20))
            if not block:
                break
            target.write(block)
            left -= len(block)
        target.write(b"\0\0\0\0")
    return pathlib.Path(temp_name), True, partial


class Recording:
    """States from read.py, with a missing end mark repaired to the last whole tick for reading."""

    def __init__(self, path):
        self.path = pathlib.Path(path)
        self.repaired, self.missing_mark, self.partial = _prepare(self.path)
        self._gen = read.states(str(self.repaired or self.path))

    def __iter__(self):
        return self._gen

    def close(self):
        close = getattr(self._gen, "close", None)
        if close:
            close()
        if self.repaired is not None:
            self.repaired.unlink(missing_ok=True)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
        return False


def _canonical_state(state):
    """Objects and weapons keyed by network id, else template and parent; local ids become these keys."""
    objects = state.get("objects") or {}
    weapons = state.get("weapons") or {}
    ref_by_id = {}
    for group in (objects, weapons):
        for oid, row in group.items():
            network = row.get("network", NO_NAME)
            if network != NO_NAME:
                ref_by_id[oid] = ("network", int(network))

    def parent_ref(value):
        if value in (NOBODY, None):
            return None
        return ref_by_id.get(value, UNLISTED)

    for group in (objects, weapons):
        for oid, row in group.items():
            if oid in ref_by_id:
                continue
            ref_by_id[oid] = ("template_parent", row.get("template"), parent_ref(row.get("parent", NOBODY)))

    def ref(value):
        if value in (NOBODY, None):
            return None
        if value in ref_by_id:
            return ref_by_id[value]
        return ("unrecorded", int(value))

    def local_ref(value):
        if value in (NOBODY, None):
            return None
        return ref_by_id.get(value, UNLISTED)

    def buckets(rows):
        by_key = {}
        for oid, row in rows.items():
            by_key.setdefault(ref_by_id[oid], []).append({**row, "parent": parent_ref(row.get("parent"))})
        for items in by_key.values():
            items.sort(key=repr)
        return by_key

    out = {}
    out["objects"] = buckets(objects)
    out["weapons"] = buckets(weapons)
    players = {}
    for pid, row in (state.get("players") or {}).items():
        players[pid] = {**row, "soldier": ref(row.get("soldier")),
                        "vehicle": local_ref(row.get("vehicle"))}
    out["players"] = players
    out["squads"] = state.get("squads") or {}
    out["round"] = state.get("round")
    out["display"] = state.get("display") or {}
    own = state.get("own")
    if own:
        changed = dict(own)
        if "soldier" in changed:
            changed["soldier"] = ref(changed["soldier"])
        if "vehicle" in changed:
            changed["vehicle"] = local_ref(changed["vehicle"])
        for key in list(changed):
            if key.startswith("weapon["):
                changed[key] = ref(changed[key])
        out["own"] = changed
    else:
        out["own"] = None
    effects = []
    for row in state.get("effects") or []:
        effects.append({**row, "object": local_ref(row.get("object")),
                        "parent": local_ref(row.get("parent"))})
    out["effects"] = effects
    out["sounds"] = state.get("sounds") or []
    frames = []
    for frame in state.get("frames") or []:
        changed = dict(frame)
        drawn = changed.get("drawn")
        if drawn is not None:
            changed["drawn"] = [{**item, "object": local_ref(item.get("object"))} for item in drawn]
        frames.append(changed)
    out["frames"] = frames
    out["received"] = state.get("received") or []
    out["steps"] = state.get("steps")
    out["actions"] = state.get("actions") or []
    out["sent"] = state.get("sent") or []
    out["tick"] = state.get("tick")
    return out


class Comparison:
    """Differences between two clients' recordings, keeping the first few with their tick and field."""

    def __init__(self, limit=20):
        self.limit = limit
        self.count = 0
        self.cases = 0
        self.truncated = False
        self.first_tick = None
        self.samples = []
        self.missing_end_mark = []

    def add(self, tick, field, value, other):
        self.count += 1
        if self.first_tick is None:
            self.first_tick = tick
        if len(self.samples) < self.limit:
            self.samples.append((tick, field, value, other))
        elif not self.truncated:
            self.truncated = True

    def add_all(self, tick, prefix, a, b):
        for field, value, other in read.differences(prefix, a, b):
            self.add(tick, field, value, other)


def _note_missing(found, side, recording):
    if recording.missing_mark:
        found.missing_end_mark.append(side)
        found.add(0, "end mark", f"{side} is missing its end mark",
                  "an incomplete last tick is ignored" if recording.partial else "the ticks before it")


def _camera(tick):
    """The camera at the end of a tick: the last frame's place and opening angle, without wall-clock time."""
    if not tick["frames"]:
        return None
    frame = tick["frames"][-1]
    return {key: value for key, value in frame.items() if key not in ("microseconds", "listed", "drawn")}


def _check_session(found, seen, cpp_steps):
    if seen < MIN_TICKS:
        found.add(0, "ticks", f"{seen} ticks compared", f"at least {MIN_TICKS} on each side")
    if cpp_steps < MIN_SESSION_STEPS:
        found.add(0, "length", f"the C++ recording: {cpp_steps} steps",
                  f"at least {MIN_SESSION_STEPS} steps (ten minutes at 30 a second)")


def _walk_pair(found, one, other):
    """Yields ticks paired by position; their tick numbers must match but need not rise."""
    while True:
        a, b = next(one, None), next(other, None)
        if a is None and b is None:
            return
        if a is None or b is None:
            kept = b if a is None else a
            which = "the C++ recording" if b is None else "the Blood recording"
            found.add(kept["tick"], "ticks", f"{which} ends", "the other goes on")
            return
        if a["tick"] != b["tick"]:
            found.add(a["tick"], "tick", a["tick"], b["tick"])
        found.cases += 1
        yield a, b


def replay_differences(cpp_path, blood_path, limit=20):
    """Compares steps, received packets, every held group and the camera on every tick."""
    found = Comparison(limit)
    seen = 0
    cpp_steps = 0
    present = [{group: False for group in
                ("objects", "own", "weapons", "players", "round", "camera", "effects", "sounds", "display")}
               for _ in range(2)]
    with Recording(cpp_path) as cpp, Recording(blood_path) as blood:
        _note_missing(found, "the C++ recording", cpp)
        _note_missing(found, "the Blood recording", blood)
        for a, b in _walk_pair(found, iter(cpp), iter(blood)):
            seen += 1
            cpp_steps += int(a.get("steps") or 0)
            ca, cb = _canonical_state(a), _canonical_state(b)
            for index, (state, raw) in enumerate(((ca, a), (cb, b))):
                present[index]["objects"] |= bool(state["objects"])
                present[index]["own"] |= state["own"] is not None
                present[index]["weapons"] |= bool(state["weapons"])
                present[index]["players"] |= bool(state["players"])
                present[index]["round"] |= state["round"] is not None
                present[index]["camera"] |= _camera(raw) is not None
                present[index]["effects"] |= bool(state["effects"])
                present[index]["sounds"] |= bool(state["sounds"])
                present[index]["display"] |= bool(state["display"])
            found.add_all(a["tick"], "steps", ca["steps"], cb["steps"])
            found.add_all(a["tick"], "received", ca["received"], cb["received"])
            for group in ("objects", "own", "weapons", "players", "squads", "round", "effects", "sounds", "display"):
                found.add_all(a["tick"], group, ca[group], cb[group])
            found.add_all(a["tick"], "camera", _camera(a), _camera(b))
        _check_session(found, seen, cpp_steps)
        for label, state in zip(("the C++ recording", "the Blood recording"), present):
            missing = [group for group, ok in state.items() if not ok]
            if missing:
                found.add(0, "empty", f"{label} has no {', '.join(missing)}", "at least one non-empty value")
        if found.cases == 0:
            found.add(0, "cases", 0, "something compared")
    return found


def sent_differences(cpp_path, blood_path, limit=20):
    """Compares the actions given to each client and the bytes each client sent on every tick."""
    found = Comparison(limit)
    seen = 0
    cpp_steps = 0
    present = [{"actions": False, "sent": False} for _ in range(2)]
    with Recording(cpp_path) as cpp, Recording(blood_path) as blood:
        _note_missing(found, "the C++ recording", cpp)
        _note_missing(found, "the Blood recording", blood)
        for a, b in _walk_pair(found, iter(cpp), iter(blood)):
            seen += 1
            cpp_steps += int(a.get("steps") or 0)
            for index, state in enumerate((a, b)):
                present[index]["actions"] |= bool(state.get("actions") or [])
                present[index]["sent"] |= bool(state.get("sent") or [])
            found.add_all(a["tick"], "steps", a.get("steps"), b.get("steps"))
            found.add_all(a["tick"], "actions", a.get("actions") or [], b.get("actions") or [])
            found.add_all(a["tick"], "sent", a.get("sent") or [], b.get("sent") or [])
        _check_session(found, seen, cpp_steps)
        for label, state in zip(("the C++ recording", "the Blood recording"), present):
            missing = [group for group, ok in state.items() if not ok]
            if missing:
                found.add(0, "empty", f"{label} has no {', '.join(missing)}", "at least one non-empty value")
        if found.cases == 0:
            found.add(0, "cases", 0, "something compared")
    return found


def drawn_differences(cpp_path, blood_path, limit=20):
    """Compares what drew at every listed frame. Returns (comparison, frames with drawn rows on each side)."""
    found = Comparison(limit)
    seen = 0
    drawn_frames = [0, 0]
    cpp_steps = 0
    with Recording(cpp_path) as cpp, Recording(blood_path) as blood:
        _note_missing(found, "the C++ recording", cpp)
        _note_missing(found, "the Blood recording", blood)
        for a, b in _walk_pair(found, iter(cpp), iter(blood)):
            seen += 1
            cpp_steps += int(a.get("steps") or 0)
            lists = []
            for index, state in enumerate((_canonical_state(a), _canonical_state(b))):
                chosen = []
                for frame in state["frames"]:
                    if frame["listed"]:
                        rows = frame.get("drawn") or []
                        if rows:
                            drawn_frames[index] += 1
                        chosen.append(rows)
                lists.append(chosen)
            found.add_all(a["tick"], "drawn", lists[0], lists[1])
        _check_session(found, seen, cpp_steps)
        for index, label in enumerate(("the C++ recording", "the Blood recording")):
            if drawn_frames[index] == 0:
                found.add(0, "drawn rows", f"{label} has no frames with drawn rows",
                          "at least one frame with drawn rows")
        if found.cases == 0:
            found.add(0, "cases", 0, "something compared")
    return found, drawn_frames[0], drawn_frames[1]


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
            for group in ("objects", "weapons", "players"):
                changed, _ = _changes_of(tick, group)
                for row in changed.values():
                    if group in ("objects", "weapons"):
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
