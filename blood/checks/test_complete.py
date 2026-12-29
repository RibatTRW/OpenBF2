"""Checks complete.py's frame, Files row, recording comparisons and Pictures row.

The recordings and pictures here are made up; no game file or game script line is used.
"""
import copy
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

CHECKS = pathlib.Path(__file__).resolve().parent
REPO = CHECKS.parents[1]
if str(CHECKS) not in sys.path:
    sys.path.insert(0, str(CHECKS))

import complete  # noqa: E402
import complete_files  # noqa: E402
import complete_pictures  # noqa: E402
import complete_record as rec  # noqa: E402


def flat(row):
    out = {}
    for name, value in row.items():
        if isinstance(value, list):
            out.update({f"{name}[{i}]": item for i, item in enumerate(value)})
        else:
            out[name] = value
    return out


def base_ticks():
    jeep_state = {"kind": 1, "network": 512, "template": "made_up_jeep", "parent": rec.NOBODY, "flags": 1,
                  "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310], "speed": [0, 0, 0],
                  "turning": [0, 0, 0], "hit_points": 900, "state": 1}
    soldier = {"kind": 0, "network": 1027, "template": "made_up_soldier", "parent": rec.NOBODY,
               "flags": 0x20001, "place": [0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5, 27.25, 300.75],
               "speed": [0, 0, 5.5], "turning": [0, 0.125, 0], "hit_points": 87.5, "state": 2}
    frame_place = [0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5, 28.75, 300.75]
    ticks = [
        {"tick": 3200, "steps": 255,
         "received": [b"\x01\x00\xff", b""], "sent": [b"\x01\x02"],
         "actions": [{"index": -2, "axis": [-32768, 0, 32767, -1, 1, 2],
                      "buttons_low": 0x80000001, "buttons_high": 0x40000000, "flag": 1}],
         "objects": ({70: copy.deepcopy(soldier), 71: copy.deepcopy(jeep_state)}, []),
         "own": {"player": 5, "soldier": 70, "vehicle": 70, "seat": 0,
                 "weapon": [72, rec.NOBODY, rec.NOBODY], "item": 3, "stamina": 0.75,
                 "first_person": 1, "opening_angle": 1.25},
         "weapons": ({72: {"network": rec.NO_NAME, "template": "made_up_rifle", "parent": 70,
                           "rounds": 29, "magazines": 4, "flags": 1, "fire_at_tick": 3210,
                           "heat": 0.5, "deviation": 1.5, "zoom": 1}}, []),
         "players": ({5: {"name": "Recorder", "team": 2, "squad": 1, "flags": 0b1100010, "kit": 0,
                          "spawn_group": 103, "spawn_at_tick": 0, "ping": 31, "soldier": 70,
                          "vehicle": 70, "score": 14, "counts": [1, 2, 3, 4, 5, -6], "rank": 7}}, []),
         "squads": ({201: {"name": "Alpha", "locked": 1, "leader": 5, "spawn_group": 12}}, []),
         "round": {"status": 1, "begin": 0, "next_change": 12.5, "winner": 0, "victory": 0,
                   "tickets": [400, 380],
                   "flags": [{"id": 103, "team": 2, "state": 1, "counter": 0.25}]},
         "effects": [{"object": 90, "template": "made_up_flash", "parent": 72,
                      "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -412, 28.5, 301]}],
         "sounds": [{"file": "made/up/shot.wav", "sample": 2, "placed": 1, "place": [-412, 28.5, 301]}],
         "display": ({"MadeUpFlag": True, "MadeUpCount": -29, "MadeUpAmount": 2.5,
                      "MadeUpText": "29 / 4", "MadeUpWide": rec.WideText("29 \u2014 4")}, []),
         "frames": [
             {"microseconds": 16667, "place": frame_place, "opening_angle": 1.25, "aspect": 1.5,
              "near": 0.0625, "far": 800,
              "drawn": [{"object": 71, "network": 512, "template": "made_up_jeep",
                         "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310]}]},
             {"microseconds": 600_000_000, "place": frame_place, "opening_angle": 1.25, "aspect": 1.5,
              "near": 0.0625, "far": 800, "drawn": None}]},
        {"tick": 3202, "steps": 255,
         "objects": ({70: {**soldier, "hit_points": 0.0}}, []),
         "weapons": ({}, [72]), "players": ({}, [5]), "squads": ({}, [201]),
         "display": ({}, ["MadeUpFlag", "MadeUpCount", "MadeUpAmount", "MadeUpText", "MadeUpWide"])},
    ]
    ticks += [{"tick": number, "steps": 255} for number in range(3203, 3272)]
    return ticks


def renumber(ticks, offset=1000, reverse=False):
    """The same session with other client-local ids and another name-table order."""
    out = copy.deepcopy(ticks)
    mapping = {}
    for tick in out:
        for group in ("objects", "weapons"):
            changed, gone = tick.get(group, ({}, []))
            ids = set(changed) | set(gone)
            if group == "objects":
                ids = {i for i in ids if i not in (rec.NOBODY,)}
                # only local ids that are object ids (not player/squad ids)
                ids = {i for i in ids if i in (70, 71, 72)}
            else:
                ids = {i for i in ids if i in (70, 71, 72)}
            for old in ids:
                mapping.setdefault(old, old + offset)
        if "objects" in tick:
            changed, gone = tick["objects"]
            tick["objects"] = ({mapping.get(k, k): v for k, v in changed.items()},
                               [mapping.get(k, k) for k in gone])
        if "weapons" in tick:
            changed, gone = tick["weapons"]
            tick["weapons"] = ({mapping.get(k, k): v for k, v in changed.items()},
                               [mapping.get(k, k) for k in gone])
    for tick in out:
        for group in ("objects", "weapons"):
            changed = tick.get(group, ({}, []))[0]
            for row in changed.values():
                if row.get("parent") in mapping:
                    row["parent"] = mapping[row["parent"]]
        if tick.get("own"):
            own = tick["own"]
            for key in ("soldier", "vehicle"):
                if own.get(key) in mapping:
                    own[key] = mapping[own[key]]
            own["weapon"] = [mapping.get(x, x) for x in own["weapon"]]
        if tick.get("players"):
            for row in tick["players"][0].values():
                for key in ("soldier", "vehicle"):
                    if row.get(key) in mapping:
                        row[key] = mapping[row[key]]
        for effect in tick.get("effects", []):
            if effect.get("parent") in mapping:
                effect["parent"] = mapping[effect["parent"]]
        for frame in tick.get("frames", []):
            for item in frame.get("drawn") or []:
                if item.get("object") in mapping:
                    item["object"] = mapping[item["object"]]
    if reverse:
        for tick in out:
            for group in ("objects", "weapons", "players", "squads"):
                pair = tick.get(group)
                if isinstance(pair, tuple) and len(pair) == 2 and isinstance(pair[0], dict):
                    tick[group] = (dict(reversed(list(pair[0].items()))), pair[1])
    return out


def png_bytes(width, height, r, g, b):
    return png_pixels(width, height, bytes([r, g, b]) * (width * height))


def png_pixels(width, height, rgb):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    stride = width * 3
    raw = b"".join(b"\x00" + rgb[y * stride:(y + 1) * stride] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def png_pattern(seed, shift=0, width=4, height=4):
    rgb = bytearray()
    for y in range(height):
        for x in range(width):
            rgb += bytes((2 + (seed % 60) * 3 + x * 2 + shift,
                          3 + (seed % 60) * 2 + y * 2 + shift * 2,
                          1 + (seed % 60) + x + y * 3 + shift * 3))
    return png_pixels(width, height, bytes(rgb))


class RecordingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.folder = pathlib.Path(cls.temp.name)
        cls.whole = rec.make_recording(cls.folder / "whole.record", base_ticks())

    def write(self, name, ticks=None):
        return rec.make_recording(self.folder / name, ticks if ticks is not None else base_ticks())

    def test_read_states_carries_unchanged_things_and_drops_gone_ones(self):
        with rec.Recording(self.whole) as recording:
            held = list(recording)
        self.assertEqual([t["tick"] for t in held[:2]], [3200, 3202])
        self.assertEqual([t["tick"] for t in held[2:]], list(range(3203, 3272)))
        self.assertEqual(held[0]["objects"][71]["network"], 512)
        self.assertEqual(held[1]["objects"][70]["hit_points"], 0.0)
        self.assertEqual(held[1]["objects"][71]["network"], 512)
        self.assertEqual(held[1]["weapons"], {})
        self.assertEqual(held[1]["players"], {})
        self.assertEqual(held[1]["squads"], {})
        self.assertEqual(held[1]["display"], {})

    def test_objects_and_weapons_match_by_network_id_or_template_and_parent(self):
        cpp_ticks = base_ticks()
        other_ticks = renumber(base_ticks(), 1000, reverse=True)
        # Local-only drawn and effect things have no network id and different C++ internal ids.
        cpp_ticks[0]["frames"][0]["drawn"].append({
            "object": 900, "network": rec.NO_NAME, "template": "made_up_tree",
            "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 6, 7]})
        other_ticks[0]["frames"][0]["drawn"].append({
            "object": 1900, "network": rec.NO_NAME, "template": "made_up_tree",
            "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 6, 7]})
        other_ticks[0]["effects"][0]["object"] += 1000
        cpp = self.write("ids-cpp.record", cpp_ticks)
        blood = self.write("ids-blood.record", other_ticks)
        self.assertEqual(rec.replay_differences(cpp, blood).count, 0)
        drawn, listed_one, listed_two = rec.drawn_differences(cpp, blood)
        self.assertEqual((drawn.count, listed_one, listed_two), (0, 1, 1))
        changed = copy.deepcopy(other_ticks)
        changed[0]["weapons"][0][1072]["rounds"] = 28
        found = rec.replay_differences(cpp, self.write("ids-weapon.record", changed))
        self.assertEqual(found.count, 1)
        self.assertIn("rounds", found.samples[0][1])
        changed = copy.deepcopy(other_ticks)
        changed[0]["objects"][0][1070]["hit_points"] = 80.0
        found = rec.replay_differences(cpp, self.write("ids-object.record", changed))
        self.assertEqual(found.count, 1)
        self.assertIn("hit_points", found.samples[0][1])

    def test_every_replay_group_and_packet_and_step_is_compared(self):
        cases = [
            ("objects", "objects", 3200, lambda t: t[0]["objects"][0][70].__setitem__("hit_points", 1.0)),
            ("own", "own", 3200, lambda t: t[0]["own"].__setitem__("opening_angle", 1.5)),
            ("weapons", "weapons", 3200, lambda t: t[0]["weapons"][0][72].__setitem__("rounds", 28)),
            ("players", "players", 3200, lambda t: t[0]["players"][0][5].__setitem__("score", 15)),
            ("squads", "squads", 3200, lambda t: t[0]["squads"][0][201].__setitem__("leader", 6)),
            ("round", "round", 3200, lambda t: t[0]["round"]["tickets"].__setitem__(0, 401)),
            ("effects", "effects", 3200, lambda t: t[0]["effects"][0]["place"].__setitem__(11, 302)),
            ("sounds", "sounds", 3200, lambda t: t[0]["sounds"][0].__setitem__("sample", 3)),
            ("display", "display", 3200, lambda t: t[0]["display"][0].__setitem__("MadeUpCount", -30)),
            ("camera", "camera", 3200, lambda t: t[0]["frames"][-1].__setitem__("opening_angle", 1.5)),
            ("steps", "steps", 3202, lambda t: t[1].__setitem__("steps", 254)),
            ("received", "received", 3200, lambda t: t[0]["received"].__setitem__(0, b"\x01\x00\xfe")),
        ]
        for label, prefix, tick, change in cases:
            with self.subTest(field=label):
                other = copy.deepcopy(base_ticks())
                change(other)
                found = rec.replay_differences(self.whole, self.write("one.record", other))
                self.assertEqual(found.count, 1)
                self.assertEqual(found.first_tick, tick)
                self.assertEqual(found.samples[0][1].split()[0], prefix)

    def test_sent_comparison_names_tick_packet_action_and_steps(self):
        same = self.write("same.record")
        self.assertEqual(rec.sent_differences(self.whole, same).count, 0)
        other = copy.deepcopy(base_ticks())
        other[0]["sent"] = [b"\x01\x02", b"\x03"]
        found = rec.sent_differences(self.whole, self.write("sent.record", other))
        self.assertEqual(found.count, 1)
        self.assertEqual(found.samples[0][1], "sent count")
        other = copy.deepcopy(base_ticks())
        other[0]["sent"] = [b"\x01\x00\xff"]
        other[1]["sent"] = [b"\x02\x00"]
        first = copy.deepcopy(other)
        first[1]["sent"] = [b"\x02\x20"]
        found = rec.sent_differences(self.write("base-sent.record", first), self.write("other-sent.record", other))
        self.assertEqual(found.count, 1)
        self.assertEqual(found.samples[0], (3202, "sent 0 byte 1", "20", "00"))
        other = copy.deepcopy(base_ticks())
        other[0]["actions"][0]["axis"][1] = 5
        found = rec.sent_differences(self.whole, self.write("action.record", other))
        self.assertEqual(found.count, 1)
        self.assertTrue(found.samples[0][1].startswith("actions 0 axis[1]"))
        other = copy.deepcopy(base_ticks())
        other[1]["steps"] = 254
        found = rec.sent_differences(self.whole, self.write("steps.record", other))
        self.assertEqual(found.count, 1)
        self.assertEqual(found.samples[0][1], "steps")

    def test_empty_or_short_recordings_never_pass(self):
        empty = self.write("empty.record", [])
        one = self.write("one.record", base_ticks()[:1])
        for left, right, name in ((empty, empty, "header only"), (one, one, "one tick")):
            with self.subTest(case=name):
                self.assertGreater(rec.replay_differences(left, right).count, 0)
                self.assertGreater(rec.sent_differences(left, right).count, 0)
                drawn = rec.drawn_differences(left, right)
                self.assertGreater(drawn[0].count, 0)

    def test_non_rising_tick_numbers_pass_and_mismatched_numbers_differ(self):
        decreasing = copy.deepcopy(base_ticks())
        decreasing[0]["tick"] = 3203
        decreasing[1]["tick"] = 3202
        repeated = copy.deepcopy(base_ticks())
        repeated[1]["tick"] = 3200
        for name, ticks in (("decreasing", decreasing), ("repeated", repeated)):
            with self.subTest(case=name):
                left = self.write("same-order.record", ticks)
                right = self.write("same-order-2.record", ticks)
                self.assertEqual(rec.replay_differences(left, right).count, 0)
                self.assertEqual(rec.sent_differences(left, right).count, 0)
                self.assertEqual(rec.drawn_differences(left, right)[0].count, 0)
        shifted = copy.deepcopy(base_ticks())
        shifted[0]["tick"] = 3201
        found = rec.replay_differences(self.whole, self.write("shifted.record", shifted))
        self.assertEqual(found.count, 1)
        self.assertEqual(found.samples[0][1], "tick")

    def test_fast_blood_replay_has_no_clock_length_requirement(self):
        fast = copy.deepcopy(base_ticks())
        for state in fast:
            for frame in state.get("frames") or []:
                frame["microseconds"] = 0
        blood = self.write("fast-blood.record", fast)
        self.assertEqual(rec.replay_differences(self.whole, blood).count, 0)
        self.assertEqual(rec.sent_differences(self.whole, blood).count, 0)
        self.assertEqual(rec.drawn_differences(self.whole, blood)[0].count, 0)

    def test_drawn_comparison_and_empty_drawn_lists(self):
        same = self.write("same-drawn.record")
        found, listed_one, listed_two = rec.drawn_differences(self.whole, same)
        self.assertEqual((found.count, listed_one, listed_two), (0, 1, 1))
        other = copy.deepcopy(base_ticks())
        other[0]["frames"][0]["drawn"][0]["place"][11] = 311
        found, _, _ = rec.drawn_differences(self.whole, self.write("drawn.record", other))
        self.assertEqual(found.count, 1)
        self.assertIn("place[11]", found.samples[0][1])
        other = copy.deepcopy(base_ticks())
        other[0]["frames"][0]["drawn"] = None
        found, listed_one, listed_two = rec.drawn_differences(self.whole, self.write("unlisted.record", other))
        self.assertEqual((found.count, listed_one, listed_two), (2, 1, 0))
        frames = []
        for _ in range(20):
            frames.append({"microseconds": 16667, "place": [0] * 12, "opening_angle": 1.25, "aspect": 1.5,
                           "near": 0.0625, "far": 800, "drawn": []})
        empty_lists = copy.deepcopy(base_ticks())
        empty_lists[0]["frames"] = copy.deepcopy(frames)
        empty_lists[1]["frames"] = copy.deepcopy(frames)
        path = self.write("empty-drawn.record", empty_lists)
        found, listed_one, listed_two = rec.drawn_differences(path, path)
        self.assertEqual((listed_one, listed_two), (0, 0))
        self.assertGreater(found.count, 0)
        self.assertTrue(any("drawn rows" in sample[1] for sample in found.samples))

    def test_missing_end_mark_uses_whole_ticks_and_cut_file_does_not_crash(self):
        whole = self.whole.read_bytes()
        no_mark = self.folder / "nomark.record"
        no_mark.write_bytes(whole[:-4])
        with rec.Recording(no_mark) as recording:
            self.assertTrue(recording.missing_mark)
            self.assertFalse(recording.partial)
            self.assertEqual(len(list(recording)), len(base_ticks()))
        found = rec.replay_differences(self.whole, no_mark)
        self.assertGreater(found.count, 0)
        self.assertIn("end mark", [sample[1] for sample in found.samples])
        self.assertTrue(found.missing_end_mark)
        cut = self.folder / "cut.record"
        cut.write_bytes(whole[:-10])
        with rec.Recording(cut) as recording:
            self.assertTrue(recording.missing_mark)
            self.assertTrue(recording.partial)
            self.assertEqual(len(list(recording)), len(base_ticks()) - 1)
        self.assertGreater(rec.replay_differences(self.whole, cut).count, 0)
        self.assertGreater(rec.sent_differences(self.whole, cut).count, 0)
        drawn = rec.drawn_differences(self.whole, cut)
        self.assertGreater(drawn[0].count, 0)
        bad = self.folder / "bad.record"
        data = bytearray(whole)
        data[20] ^= 0x10
        bad.write_bytes(data)
        with self.assertRaises(rec.Damaged):
            list(rec.Recording(bad))

    def test_counting_continues_after_the_sample_limit(self):
        template = copy.deepcopy(base_ticks()[0])
        one, two = [], []
        for index in range(71):
            first = copy.deepcopy(template)
            second = copy.deepcopy(template)
            first["tick"] = second["tick"] = 3200 + index
            first["objects"][0][70]["hit_points"] = float(index if index < 40 else 0.0)
            second["objects"][0][70]["hit_points"] = float(index + 1 if index < 40 else 0.0)
            one.append(first)
            two.append(second)
        found = rec.replay_differences(self.write("many-one.record", one),
                                       self.write("many-two.record", two), limit=20)
        self.assertEqual(found.cases, 71)
        self.assertEqual(found.count, 40)
        self.assertEqual(len(found.samples), 20)
        self.assertTrue(found.truncated)

    def test_duplicate_rows_and_unrecorded_references_are_compared(self):
        # Two local objects with the same template and parent must not overwrite each other.
        first = copy.deepcopy(base_ticks())
        second = copy.deepcopy(base_ticks())
        extra = {"kind": 0, "network": rec.NO_NAME, "template": "made_up_tree", "parent": rec.NOBODY,
                 "flags": 0, "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 6, 7], "speed": [0, 0, 0],
                 "turning": [0, 0, 0], "hit_points": 10.0, "state": 0}
        changed_extra = {**extra, "hit_points": 11.0}
        first[0]["objects"] = ({**first[0]["objects"][0], 80: extra}, first[0]["objects"][1])
        second[0]["objects"] = ({**second[0]["objects"][0], 80: changed_extra}, second[0]["objects"][1])
        for side in (first, second):
            changed, gone = side[1]["objects"]
            side[1]["objects"] = (changed, gone + [80])
        found = rec.replay_differences(self.write("dup-one.record", first),
                                       self.write("dup-two.record", second))
        self.assertEqual(found.count, 1)
        self.assertIn("hit_points", found.samples[0][1])
        # Two same-key objects against one must show the count difference.
        two_trees = copy.deepcopy(base_ticks())
        one_tree = copy.deepcopy(base_ticks())
        two_trees[0]["objects"] = ({**two_trees[0]["objects"][0], 80: extra,
                                    81: {**extra, "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, 8, 9, 10]}},
                                   two_trees[0]["objects"][1])
        one_tree[0]["objects"] = ({**one_tree[0]["objects"][0], 80: extra},
                                  one_tree[0]["objects"][1])
        found = rec.replay_differences(self.write("tree-two.record", two_trees),
                                       self.write("tree-one.record", one_tree))
        self.assertGreater(found.count, 0)
        self.assertTrue(any("count" in sample[1] for sample in found.samples))
        # An unrecorded reference is not the same as no reference or another id.
        base = copy.deepcopy(base_ticks())
        base[0]["players"][0][5]["soldier"] = 555
        other = copy.deepcopy(base)
        other[0]["players"][0][5]["soldier"] = 556
        found = rec.replay_differences(self.write("ref-a.record", base),
                                       self.write("ref-b.record", other))
        self.assertEqual(found.count, 1)
        other = copy.deepcopy(base)
        other[0]["players"][0][5]["soldier"] = rec.NOBODY
        found = rec.replay_differences(self.write("ref-c.record", base),
                                       self.write("ref-d.record", other))
        self.assertGreater(found.count, 0)

    def test_unlisted_parent_ids_compare_by_marker_and_differ_from_none(self):
        first = copy.deepcopy(base_ticks())
        second = copy.deepcopy(base_ticks())
        first[0]["weapons"][0][72]["parent"] = 999
        second[0]["weapons"][0][72]["parent"] = 1999
        found = rec.replay_differences(self.write("parent-one.record", first),
                                       self.write("parent-two.record", second))
        self.assertEqual(found.count, 0)
        first = copy.deepcopy(base_ticks())
        second = copy.deepcopy(base_ticks())
        first[0]["effects"][0]["parent"] = 999
        second[0]["effects"][0]["parent"] = rec.NOBODY
        found = rec.replay_differences(self.write("effect-parent-one.record", first),
                                       self.write("effect-parent-two.record", second))
        self.assertEqual(found.count, 1)
        self.assertTrue(found.samples[0][1].startswith("effects"))

    def test_unlisted_vehicle_ids_compare_by_marker_and_differ_from_none(self):
        first = copy.deepcopy(base_ticks())
        second = copy.deepcopy(base_ticks())
        first[0]["players"][0][5]["vehicle"] = 999
        first[0]["own"]["vehicle"] = 999
        second[0]["players"][0][5]["vehicle"] = 1999
        second[0]["own"]["vehicle"] = 1999
        found = rec.replay_differences(self.write("vehicle-one.record", first),
                                       self.write("vehicle-two.record", second))
        self.assertEqual(found.count, 0)
        second = copy.deepcopy(first)
        second[0]["players"][0][5]["vehicle"] = rec.NOBODY
        found = rec.replay_differences(self.write("vehicle-player.record", first),
                                       self.write("vehicle-player-none.record", second))
        self.assertEqual(found.count, 1)
        self.assertTrue(found.samples[0][1].startswith("players"))
        second = copy.deepcopy(first)
        second[0]["own"]["vehicle"] = rec.NOBODY
        found = rec.replay_differences(self.write("vehicle-own.record", first),
                                       self.write("vehicle-own-none.record", second))
        self.assertEqual(found.count, 1)
        self.assertTrue(found.samples[0][1].startswith("own"))

    def test_short_empty_sessions_fail_and_sparse_drawn_lists_match(self):
        short = base_ticks()[:2]
        empty_ticks = [{"tick": 3200, "steps": 1}, {"tick": 3201, "steps": 1}]
        cases = [("short", short), ("two empty ticks", empty_ticks)]
        for name, ticks in cases:
            with self.subTest(case=name):
                path = self.write("short-empty.record", ticks)
                self.assertGreater(rec.replay_differences(path, path).count, 0)
                self.assertGreater(rec.sent_differences(path, path).count, 0)
                self.assertGreater(rec.drawn_differences(path, path)[0].count, 0)
        # A single empty drawn list is allowed, and one drawn frame per session matches here; only
        # frames with drawn rows count towards the 40 in Values drawn.
        frames = [{"microseconds": 16667, "place": [0] * 12, "opening_angle": 1.25, "aspect": 1.5,
                   "near": 0.0625, "far": 800, "drawn": []} for _ in range(20)]
        frames[0]["drawn"] = [{"object": 71, "network": 512, "template": "made_up_jeep",
                               "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310]}]
        sparse = copy.deepcopy(base_ticks())
        sparse[0]["frames"] = copy.deepcopy(frames)
        sparse[1]["frames"] = []
        path = self.write("sparse-drawn.record", sparse)
        found, drawn_one, drawn_two = rec.drawn_differences(path, path)
        self.assertEqual((found.count, drawn_one, drawn_two), (0, 1, 1))

    def test_display_types_are_compared_with_their_values(self):
        cases = [
            ("bool against int", lambda d: d.__setitem__("MadeUpFlag", 1)),
            ("float against int", lambda d: d.__setitem__("MadeUpCount", -29.0)),
            ("wide text against text", lambda d: d.__setitem__("MadeUpText", rec.WideText("29 / 4"))),
        ]
        for name, change in cases:
            with self.subTest(case=name):
                other = copy.deepcopy(base_ticks())
                change(other[0]["display"][0])
                found = rec.replay_differences(self.whole, self.write("display-type.record", other))
                self.assertEqual(found.count, 1)
                self.assertTrue(found.samples[0][1].startswith("display"))


class FilesRowTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = pathlib.Path(self.temp.name)
        self.checks = self.work / "checks"
        self.blood = self.work / "blood"
        self.checks.mkdir()
        self.blood.mkdir()

    def fixture(self, manifest, coverage, files):
        (self.checks / complete_files.MANIFEST).write_text(manifest, encoding="utf-8")
        (self.checks / complete_files.COVERAGE).write_text(coverage, encoding="utf-8")
        for name, text in files.items():
            path = self.blood / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")

    def test_small_fixture_counts_and_exception_paths(self):
        manifest = ("sys\t10\tGame/A.cpp\tno\n"
                    "sys\t20\tMenu/PunkBusterMenu.h\tno\n"
                    "sys\t30\tGame/U.cpp\tno\n"
                    "sys\t4\tGame/X.cpp\tno\n"
                    "sys\t5\tGame/Z.cpp\tno\n")
        coverage = ("Game/A.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
                    "Menu/PunkBusterMenu.h\texception\tpunkbuster\t\n"
                    "Game/X.cpp\tfollowed\tpkg/missing.blood\tpub fn read_x(\n")
        self.fixture(manifest, coverage, {"pkg/a.blood": "pub fn read_a(x: u8) -> u8 { x }\n"})
        manifest_rows, total, problems = complete_files.read_manifest(self.checks)
        self.assertEqual((len(manifest_rows), total, problems), (5, 69, 0))
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["cases"], info["followed"], info["exceptions"], info["unnamed"], info["broken"],
                          info["invalid"], info["stale"], info["differences"]),
                         (5, 1, 1, 2, 1, 0, 0, 3))

    def test_comments_and_indentation_do_not_anchor_a_claim(self):
        manifest = ("sys\t10\tGame/A.cpp\tno\nsys\t20\tGame/B.cpp\tno\nsys\t30\tGame/C.cpp\tno\n")
        coverage = ("Game/A.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
                    "Game/B.cpp\tfollowed\tpkg/b.blood\tpub fn read_b(\n"
                    "Game/C.cpp\tfollowed\tpkg/c.blood\tpub fn read_c(\n")
        self.fixture(manifest, coverage, {
            "pkg/a.blood": "// pub fn read_a(\n",
            "pkg/b.blood": "/*\npub fn read_b(\n*/\n",
            "pkg/c.blood": "  pub fn read_c(\n",
        })
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["followed"], info["broken"]), (0, 3))
        files = {"pkg/a.blood": "pub fn read_a(x: u8) -> u8 { x }\n",
                 "pkg/b.blood": "pub fn read_b(x: u8) -> u8 { x }\n",
                 "pkg/c.blood": "pub fn read_c(x: u8) -> u8 { x }\n"}
        self.fixture(manifest, coverage, files)
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["followed"], info["broken"]), (3, 0))

    def test_shared_anchor_and_unbound_exception_are_invalid(self):
        manifest = "sys\t10\tGame/A.cpp\tno\nsys\t20\tGame/B.cpp\tno\nsys\t30\tGame/C.cpp\tno\n"
        coverage = ("Game/A.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
                    "Game/B.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
                    "Game/C.cpp\texception\tvoice-chat\t\n")
        self.fixture(manifest, coverage, {"pkg/a.blood": "pub fn read_a(x: u8) -> u8 { x }\n"})
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["followed"], info["invalid"]), (0, 3))
        self.assertIn("shared", info["note"])
        self.assertIn("does not cover", info["note"])
        # Two spellings matching the same declaration line are one shared anchor.
        coverage = ("Game/A.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
                    "Game/B.cpp\tfollowed\tpkg/a.blood\tpub fn read_a\n"
                    "Game/C.cpp\texception\tvoice-chat\t\n")
        self.fixture(manifest, coverage, {"pkg/a.blood": "pub fn read_a(x: u8) -> u8 { x }\n"})
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["followed"], info["invalid"]), (0, 3))
        self.assertIn("shared", info["note"])

    def test_anchor_matches_whole_name_only(self):
        manifest = "sys\t10\tGame/A.cpp\tno\nsys\t20\tGame/B.cpp\tno\n"
        coverage = ("Game/A.cpp\tfollowed\tpkg/a.blood\tpub struct Console\n"
                    "Game/B.cpp\tfollowed\tpkg/b.blood\tpub struct Console\n")
        self.fixture(manifest, coverage, {
            "pkg/a.blood": "pub struct ConsoleGone { n: u8 }\n",
            "pkg/b.blood": "pub struct Console { n: u8 }\n",
        })
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["followed"], info["broken"], info["invalid"]), (1, 1, 0))

    def test_exception_categories_allow_only_their_real_files(self):
        manifest = ("sys\t10\tGame/GameServerSettings.cpp\tno\n"
                    "sys\t20\tMenu/SwiffHost.cpp\tno\n"
                    "sys\t30\tGame/A.cpp\tno\n")
        coverage = ("Game/GameServerSettings.cpp\texception\thosting-in-client-process\t\n"
                    "Menu/SwiffHost.cpp\texception\thosting-in-client-process\t\n"
                    "Game/A.cpp\texception\tvoice-chat\t\n")
        self.fixture(manifest, coverage, {})
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["exceptions"], info["invalid"], info["unnamed"], info["differences"]),
                         (1, 2, 0, 2))
        self.assertIn("Menu/SwiffHost.cpp: exception hosting-in-client-process does not cover this path",
                      info["note"])

    def test_manifest_and_stale_claims_are_reported(self):
        manifest = "bad line\nsys\t10\tGame/A.cpp\tbad\nsys\t20\tGame/A.cpp\tno\nsys\t30\tGame/B.cpp\tno\n"
        coverage = "Game/B.cpp\tfollowed\tpkg/b.blood\tpub fn read_b(\nGame/Ghost.cpp\tfollowed\tpkg/a.blood\tpub fn read_a(\n"
        self.fixture(manifest, coverage, {"pkg/a.blood": "pub fn read_a(x: u8) -> u8 { x }\n",
                                         "pkg/b.blood": "pub fn read_b(x: u8) -> u8 { x }\n"})
        info = complete_files.evaluate(self.checks, self.blood)
        self.assertEqual((info["manifest_problems"], info["coverage_problems"], info["stale"], info["differences"]),
                         (2, 0, 1, 4))

    def test_client_list_missing_and_mismatch_count_but_extra_manifest_is_noted(self):
        manifest = ("sys\t10\tGame/A.cpp\tno\nsys\t20\tGame/B.cpp\tno\n"
                    "sys\t30\tGame/C.cpp\tno\nsys\t40\tGame/D.cpp\tno\n")
        coverage = ""
        self.fixture(manifest, coverage, {})
        complete = self.work / "client-files.txt"
        complete.write_text("system\tclient lines\tfile\tfollowed\n"
                            "sys\t10\tGame/A.cpp\tno\nsys\t20\tGame/B.cpp\tno\n"
                            "sys\t99\tGame/C.cpp\tno\n", encoding="utf-8")
        info = complete_files.evaluate(self.checks, self.blood, complete)
        # D is extra in the manifest; C has another count and is also matched; A/B match.
        self.assertIn("0 missing, 1 with another system, count or followed flag, 1 extra", info["note"])
        self.assertEqual(info["differences"], 5)
        missing = self.work / "only-two.txt"
        missing.write_text("system\tclient lines\tfile\tfollowed\n"
                           "sys\t10\tGame/A.cpp\tno\nsys\t5\tGame/Q.cpp\tno\n", encoding="utf-8")
        info2 = complete_files.evaluate(self.checks, self.blood, missing)
        self.assertIn("1 missing", info2["note"])
        self.assertEqual(info2["differences"], 5)

    def test_real_manifest_and_files_row_invariants(self):
        manifest, total, problems = complete_files.read_manifest(CHECKS)
        self.assertEqual(problems, 0)
        self.assertGreater(len(manifest), 0)
        for path in ("Game/Objects/Game/DestroyableWindow.cpp", "Game/GameServerSettings.cpp",
                     "Game/GameLogic/ScoreSystem/ScoreManager.cpp", "IO/Input/InputManager.cpp",
                     "Game/Objects/Game/ModuleWorldObjTemplGame.cpp"):
            self.assertIn(path, manifest)
        info = complete_files.evaluate(CHECKS, REPO / "blood")
        self.assertGreater(info["followed"], 0)
        self.assertEqual((info["broken"], info["invalid"], info["stale"]), (0, 0, 0))

    def test_a_broken_blood_line_makes_the_files_row_fail(self):
        ctx = complete.Ctx(work=self.work / "work", recordings=self.work / "none",
                           pictures=self.work / "none", blood_root=REPO / "blood", checks_dir=CHECKS)
        clean = complete.files_row(ctx)
        self.assertEqual(clean.result, "different")
        self.assertTrue(clean.damaged.startswith("caught ("))
        broken_root = self.work / "broken-blood"
        shutil.copytree(REPO / "blood", broken_root)
        target, old, new = complete_files.DAMAGE
        file = broken_root / target
        text = file.read_text(encoding="utf-8")
        self.assertEqual(text.count(old), 1)
        file.write_text(text.replace(old, new), encoding="utf-8")
        clean_info = complete_files.evaluate(CHECKS, REPO / "blood")
        broken_info = complete_files.evaluate(CHECKS, broken_root)
        self.assertGreater(broken_info["broken"], 0)
        self.assertGreater(broken_info["differences"], clean_info["differences"])
        ctx_broken = complete.Ctx(work=self.work / "work2", recordings=self.work / "none",
                                  pictures=self.work / "none", blood_root=broken_root, checks_dir=CHECKS)
        missed = complete.files_row(ctx_broken)
        self.assertTrue(missed.damaged.startswith("MISSED"))


class PictureTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = pathlib.Path(self.temp.name) / "pictures"
        self.folder.mkdir()
        self.views = [("place", f"p{i}") for i in range(20)] + [("moment", f"m{i}") for i in range(20)]
        (self.folder / "views.tsv").write_text("\n".join(f"{kind}\t{name}" for kind, name in self.views) + "\n")
        for index, (_, name) in enumerate(self.views):
            self.write_view(name, index)

    def write_view(self, name, seed, width=4, height=4):
        (self.folder / f"cpp-{name}-1.png").write_bytes(png_pattern(seed, 0, width, height))
        (self.folder / f"cpp-{name}-2.png").write_bytes(png_pattern(seed, 11, width, height))
        (self.folder / f"blood-{name}.png").write_bytes(png_pattern(seed, 5, width, height))

    def test_clean_pictures_pass_and_a_changed_pixel_fails(self):
        clean = complete_pictures.evaluate(self.folder)
        self.assertEqual((clean["result"], clean["differences"]), ("same", 0))
        (self.folder / "blood-m3.png").write_bytes(png_pattern(23, 50))
        changed = complete_pictures.evaluate(self.folder)
        self.assertEqual(changed["result"], "different")
        self.assertGreater(changed["differences"], 0)
        (self.folder / "cpp-m3-2.png").unlink()
        missing = complete_pictures.evaluate(self.folder)
        self.assertEqual(missing["result"], "not checked")

    def test_duplicate_names_and_bad_dimensions_do_not_pass(self):
        (self.folder / "views.tsv").write_text(
            "\n".join(["place\tsame"] * 20 + ["moment\tsame"] * 20) + "\n")
        for suffix in ("cpp-same-1.png", "cpp-same-2.png", "blood-same.png"):
            (self.folder / suffix).write_bytes(png_pattern(1, 0))
        duplicates = complete_pictures.evaluate(self.folder)
        self.assertEqual(duplicates["result"], "different")
        # restore unique names and files
        (self.folder / "views.tsv").write_text("\n".join(f"{kind}\t{name}" for kind, name in self.views) + "\n")
        for index, (_, name) in enumerate(self.views):
            self.write_view(name, index)
        for suffix in ("cpp-p0-1.png", "cpp-p0-2.png", "blood-p0.png"):
            (self.folder / suffix).write_bytes(png_bytes(0, 0, 10, 20, 30))
        zero = complete_pictures.evaluate(self.folder)
        self.assertEqual(zero["result"], "different")
        (self.folder / "cpp-p0-1.png").write_bytes(png_pattern(99, 0, 2, 1))
        (self.folder / "cpp-p0-2.png").write_bytes(png_pattern(99, 11, 1, 2))
        (self.folder / "blood-p0.png").write_bytes(png_pattern(99, 5, 2, 1))
        transposed = complete_pictures.evaluate(self.folder)
        self.assertEqual(transposed["result"], "different")

    def test_full_range_reference_pair_is_refused(self):
        (self.folder / "cpp-p1-1.png").write_bytes(
            png_pixels(2, 1, bytes([0, 0, 0, 1, 1, 1])))
        (self.folder / "cpp-p1-2.png").write_bytes(
            png_pixels(2, 1, bytes([255, 255, 255, 254, 254, 254])))
        (self.folder / "blood-p1.png").write_bytes(
            png_pixels(2, 1, bytes([255, 255, 255, 0, 0, 0])))
        result = complete_pictures.evaluate(self.folder)
        self.assertEqual(result["result"], "different")
        self.assertGreater(result["differences"], 0)

    def test_blank_or_repeated_pictures_do_not_pass(self):
        for index, (_, name) in enumerate(self.views):
            for role in ("cpp-" + name + "-1.png", "cpp-" + name + "-2.png", "blood-" + name + ".png"):
                shade = (index * 3 + (7 if "-2." in role else 0)) & 255
                (self.folder / role).write_bytes(png_bytes(2, 2, shade, shade, shade))
        blank = complete_pictures.evaluate(self.folder)
        self.assertEqual(blank["result"], "different")
        self.assertGreater(blank["differences"], 0)
        picture = png_pattern(5, 0)
        for _, name in self.views:
            for suffix in ("cpp-" + name + "-1.png", "cpp-" + name + "-2.png", "blood-" + name + ".png"):
                (self.folder / suffix).write_bytes(picture)
        repeated = complete_pictures.evaluate(self.folder)
        self.assertEqual(repeated["result"], "different")
        self.assertGreater(repeated["differences"], 0)

    def test_stale_blood_picture_is_refused(self):
        self.assertEqual(complete_pictures.evaluate(self.folder)["result"], "same")
        os.utime(self.folder / "blood-p0.png", (1, 1))
        result = complete_pictures.evaluate(self.folder, source_mtime=2)
        self.assertEqual(result["result"], "different")
        self.assertGreater(result["differences"], 0)
        self.assertIn("older than the Blood sources", result["note"])
        blood_root = pathlib.Path(self.temp.name) / "blood"
        (blood_root / "pkg").mkdir(parents=True)
        source = blood_root / "pkg" / "made_up.blood"
        source.write_text("", encoding="utf-8")
        os.utime(source, (2, 2))
        ctx = complete.Ctx(work=pathlib.Path(self.temp.name) / "work",
                           recordings=self.folder, pictures=self.folder, blood_root=blood_root,
                           checks_dir=CHECKS)
        row = complete.pictures_row(ctx)
        self.assertEqual(row.result, "different")
        self.assertIn("1 Blood pictures are older", row.note)


class RowsTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = pathlib.Path(self.temp.name)
        self.recordings = self.work / "recordings"
        self.recordings.mkdir()
        self.ctx = complete.Ctx(work=self.work / "scratch", recordings=self.recordings,
                                pictures=self.recordings / "pictures", blood_root=REPO / "blood",
                                checks_dir=CHECKS)

    def session_ticks(self):
        ticks = copy.deepcopy(base_ticks())
        frame = copy.deepcopy(ticks[0]["frames"][0])
        last = copy.deepcopy(frame)
        last["microseconds"] = 600_000_000
        ticks[0]["frames"] = [copy.deepcopy(frame) for _ in range(19)] + [last]
        ticks[1]["frames"] = []
        return ticks

    def write_pair(self, edit_blood=None, edit_cpp=None):
        ticks = self.session_ticks()
        cpp = copy.deepcopy(ticks)
        blood = copy.deepcopy(ticks)
        # A real replay cannot repeat the C++ frame times.
        for state in blood:
            for frame in state.get("frames", []):
                frame["microseconds"] += 1
        if edit_cpp:
            edit_cpp(cpp)
        if edit_blood:
            edit_blood(blood)
        cpp_names = ["gaza_2.record", "Gulf_of_Oman.record"]
        for name in cpp_names:
            rec.make_recording(self.recordings / name, cpp)
            blood_path = self.recordings / f"blood-{name}"
            rec.make_recording(blood_path, blood)
            stamp = 4_000_000_000
            os.utime(blood_path, (stamp, stamp))
        return cpp_names

    def test_recordings_without_blood_or_with_wrong_session_names_are_not_checked(self):
        for name, row in (("Replay", complete.replay_row(self.ctx)),
                          ("Sent", complete.sent_row(self.ctx)),
                          ("Values drawn", complete.drawn_row(self.ctx))):
            with self.subTest(row=name):
                self.assertEqual(row.result, "not checked")
                self.assertEqual(row.damaged, "not checked")
        ticks = self.session_ticks()
        rec.make_recording(self.recordings / "gaza_2.record", ticks)
        rec.make_recording(self.recordings / "Gulf_of_Oman.record", ticks)
        for name, row in (("Replay", complete.replay_row(self.ctx)),
                          ("Sent", complete.sent_row(self.ctx)),
                          ("Values drawn", complete.drawn_row(self.ctx))):
            with self.subTest(row=name):
                self.assertEqual(row.result, "not built")
        for path in list(self.recordings.glob("*.record")):
            path.unlink()
        rec.make_recording(self.recordings / "gaza_one.record", ticks)
        rec.make_recording(self.recordings / "gaza_two.record", ticks)
        self.assertEqual(complete.replay_row(self.ctx).result, "not checked")

    def test_matching_recordings_say_same_and_a_difference_says_different(self):
        self.write_pair()
        replay, sent, drawn = complete.replay_row(self.ctx), complete.sent_row(self.ctx), complete.drawn_row(self.ctx)
        self.assertEqual((replay.result, replay.differences), ("same", 0))
        self.assertEqual((sent.result, sent.differences), ("same", 0))
        self.assertEqual((drawn.result, drawn.differences), ("same", 0))
        self.assertGreater(replay.cases, 0)
        self.assertEqual(drawn.cases, 40)
        self.write_pair(edit_blood=lambda t: t[0]["objects"][0][70].__setitem__("hit_points", 1.0))
        self.assertEqual(complete.replay_row(self.ctx).result, "different")
        self.write_pair(edit_blood=lambda t: t[0].__setitem__("sent", [b"\x00"]))
        self.assertEqual(complete.sent_row(self.ctx).result, "different")
        self.write_pair(edit_blood=lambda t: t[0]["frames"][0]["drawn"][0]["place"].__setitem__(11, 999))
        self.assertEqual(complete.drawn_row(self.ctx).result, "different")

    def test_values_drawn_counts_only_frames_with_drawn_rows(self):
        ticks = self.session_ticks()
        for frame in ticks[0]["frames"][1:]:
            frame["drawn"] = []
        for name in ("gaza_2.record", "Gulf_of_Oman.record"):
            rec.make_recording(self.recordings / name, ticks)
            blood = copy.deepcopy(ticks)
            for state in blood:
                for frame in state.get("frames", []):
                    frame["microseconds"] += 1
            blood_path = self.recordings / f"blood-{name}"
            rec.make_recording(blood_path, blood)
            os.utime(blood_path, (4_000_000_000, 4_000_000_000))
        row = complete.drawn_row(self.ctx)
        self.assertEqual(row.result, "different")
        self.assertIn("only 2 frames with drawn rows", row.note)

    def test_values_drawn_requires_drawn_rows_in_each_session(self):
        full = self.session_ticks()
        frame = copy.deepcopy(full[0]["frames"][0])
        full[0]["frames"] = [copy.deepcopy(frame) for _ in range(40)]
        empty = copy.deepcopy(full)
        for frame in empty[0]["frames"]:
            frame["drawn"] = []
        for name, ticks in (("gaza_2.record", full), ("Gulf_of_Oman.record", empty)):
            rec.make_recording(self.recordings / name, ticks)
            blood = copy.deepcopy(ticks)
            for state in blood:
                for frame in state.get("frames", []):
                    frame["microseconds"] += 1
            blood_path = self.recordings / f"blood-{name}"
            rec.make_recording(blood_path, blood)
            os.utime(blood_path, (4_000_000_000, 4_000_000_000))
        row = complete.drawn_row(self.ctx)
        self.assertEqual(row.result, "different")
        self.assertIn("no frames with drawn rows", row.note)
        self.assertEqual(row.cases, 40)

    def test_empty_recordings_do_not_pass(self):
        def empty_ticks(microseconds):
            return [
                {"tick": 3200, "steps": 1, "frames": [
                    {"microseconds": microseconds, "place": [0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0],
                     "opening_angle": 1.25, "aspect": 1.5, "near": 0.0625, "far": 800, "drawn": None}]},
                {"tick": 3201, "steps": 1},
            ]
        for label, cpp_ticks, blood_ticks in (
                ("header only", [], []),
                ("two empty ticks", empty_ticks(0), empty_ticks(1))):
            for name in ("gaza_2.record", "Gulf_of_Oman.record"):
                rec.make_recording(self.recordings / name, cpp_ticks)
                blood = self.recordings / f"blood-{name}"
                rec.make_recording(blood, blood_ticks)
                os.utime(blood, (4_000_000_000, 4_000_000_000))
            for name, row in (("Replay", complete.replay_row(self.ctx)),
                              ("Sent", complete.sent_row(self.ctx)),
                              ("Values drawn", complete.drawn_row(self.ctx))):
                with self.subTest(case=label, row=name):
                    self.assertNotEqual(row.result, "same")
                    self.assertEqual(row.result, "different")

    def test_copied_cpp_recording_is_refused(self):
        self.write_pair()
        blood = self.recordings / "blood-gaza_2.record"
        blood.write_bytes((self.recordings / "gaza_2.record").read_bytes())
        os.utime(blood, (4_000_000_000, 4_000_000_000))
        for name, row in (("Replay", complete.replay_row(self.ctx)),
                          ("Sent", complete.sent_row(self.ctx)),
                          ("Values drawn", complete.drawn_row(self.ctx))):
            with self.subTest(row=name):
                self.assertEqual(row.result, "different")
                self.assertIn("same content", row.note)

    def test_exact_session_names_are_preferred_and_ambiguous_names_refused(self):
        self.write_pair()
        ticks = self.session_ticks()
        for name in ("gaza_2-old.record", "gaza_extra.record"):
            rec.make_recording(self.recordings / name, ticks)
        sessions, why = complete.find_sessions(self.recordings)
        self.assertEqual([path.name for _, path in sessions], ["gaza_2.record", "Gulf_of_Oman.record"])
        (self.recordings / "gaza_2.record").unlink()
        sessions, why = complete.find_sessions(self.recordings)
        self.assertIsNone(sessions)
        self.assertIn("more than one", why)
        (self.recordings / "gaza_extra.record").unlink()
        sessions, why = complete.find_sessions(self.recordings)
        self.assertEqual([path.name for _, path in sessions], ["gaza_2-old.record", "Gulf_of_Oman.record"])

    def test_stale_cut_or_symlinked_blood_recording_is_refused_without_crashing(self):
        self.write_pair()
        blood = self.recordings / "blood-gaza_2.record"
        os.utime(blood, (1, 1))
        stale = complete.replay_row(self.ctx)
        self.assertEqual(stale.result, "different")
        self.assertIn("older than the Blood sources", stale.note)
        # symlink to the C++ recording
        blood.unlink()
        os.symlink(self.recordings / "gaza_2.record", blood)
        linked = complete.replay_row(self.ctx)
        self.assertEqual(linked.result, "different")
        self.assertIn("same file", linked.note)
        blood.unlink()
        self.write_pair()
        data = blood.read_bytes()
        blood.write_bytes(data[:-10])
        os.utime(blood, (4_000_000_000, 4_000_000_000))
        cut = complete.replay_row(self.ctx)
        self.assertEqual(cut.result, "different")
        self.assertIn("end mark missing", cut.note)
        rows = complete.run(self.ctx)
        self.assertEqual(len(rows), 8)
        self.assertEqual(rows[0].name, "Files")

    def test_broken_copy_reports_caught_missed_and_pending(self):
        caught = complete.Row("Files", damaged="caught (1)")
        pending = complete.Row("Replay", damaged="not checked")
        row = complete.broken_row([caught, pending], True)
        self.assertEqual(row.result, "not built")
        self.assertIn("Files", row.note)
        self.assertIn("Replay", row.note)
        missed = complete.broken_row([complete.Row("Files", damaged="MISSED"), caught], True)
        self.assertEqual((missed.result, missed.differences), ("different", 1))
        done = complete.broken_row([caught, complete.Row("Sent", damaged="caught (1)")], True)
        self.assertEqual((done.result, done.differences), ("same", 0))
        skipped = complete.broken_row([caught], False)
        self.assertEqual(skipped.result, "not built")

    def test_command_prints_the_frame_and_refuses_to_call_an_empty_run_complete(self):
        empty = self.work / "empty"
        empty.mkdir()
        done = subprocess.run([sys.executable, CHECKS / "complete.py", "--recordings", empty,
                               "--work", self.work / "cli-work", "--no-damage"],
                              capture_output=True, text=True)
        self.assertEqual(done.returncode, 1)
        for line in ("| Files", "| Replay", "| Sent", "| Values drawn", "| Pictures", "| Hands", "| Live",
                     "| Broken copy"):
            self.assertIn(line, done.stdout)
        self.assertIn("not complete: 8 of 8 rows are not same", done.stdout)
        self.assertNotIn("\ncomplete\n", done.stdout)
        replay = next(line for line in done.stdout.splitlines() if line.startswith("| Replay"))
        self.assertIn("not checked", replay)
        self.assertNotIn("same", replay)


if __name__ == "__main__":
    unittest.main()
