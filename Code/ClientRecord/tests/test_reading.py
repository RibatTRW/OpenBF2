"""What Format.h writes, read.py reads back. Run by Code/ClientRecord/check.sh, or alone:

    python3 -m unittest discover Code/ClientRecord/tests

write.cpp writes the recording with the code the client itself uses; every value it holds is typed
again here. Source of the intent: a later client is compared with these recordings tick by tick, so
each group has to come back whole and a damaged byte has to be named by its tick and its field.
"""
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import read  # noqa: E402

GONE = read.NOBODY
JEEP = {"kind": 1, "network": 512, "template": "made_up_jeep", "parent": GONE, "flags": 1,
        "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -400, 26, 310], "speed": [0, 0, 0], "turning": [0, 0, 0],
        "hit_points": 900, "state": 1}


def flat(row):
    """Spells {"speed": [1, 2]} as the reader does: {"speed[0]": 1, "speed[1]": 2}."""
    out = {}
    for name, value in row.items():
        out.update({f"{name}[{i}]": v for i, v in enumerate(value)} if isinstance(value, list) else {name: value})
    return out


class Reading(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.folder = pathlib.Path(folder.name)
        subprocess.run([os.environ.get("CXX", "g++"), "-std=gnu++14", "-Wall", "-Wextra", "-Werror", "-o",
                        cls.folder / "write", HERE / "write.cpp"], check=True)
        cls.whole = cls.write("whole.record")

    @classmethod
    def write(cls, name, *words):
        path = cls.folder / name
        subprocess.run([cls.folder / "write", path, *words], check=True)
        return path

    def run_reader(self, *words):
        """What a person sees who runs read.py: its status and everything it printed."""
        done = subprocess.run([sys.executable, HERE.parent / "read.py", *map(str, words)],
                              capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr

    def damaged(self, at, change):
        data = bytearray(self.whole.read_bytes())
        data[at] ^= change
        return self.other_file(data)

    def other_file(self, data):
        path = self.folder / "damaged.record"
        path.write_bytes(data)
        return path

    def test_every_group_comes_back(self):
        first, second = read.ticks(self.whole)
        self.assertEqual((first["tick"], first["steps"], second["tick"], second["steps"]), (3200, 1, 3202, 2))
        self.assertEqual(first["received"], [b"\x01\x00\xff", b""])
        self.assertEqual(first["sent"], [])
        self.assertEqual(first["actions"], [flat({
            "index": 4000000000 - 2**32, "axis": [-32768, 0, 32767, -1, 1, 2],
            "buttons_low": 0x80000001, "buttons_high": 0x40000000, "flag": 1})])
        self.assertEqual(first["objects"], ({
            70: flat({"kind": 0, "network": 1027, "template": "made_up_soldier", "parent": GONE, "flags": 0x20001,
                      "place": [0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5, 27.25, 300.75], "speed": [0, 0, 5.5],
                      "turning": [0, 0.125, 0], "hit_points": 87.5, "state": 2}),
            71: flat(JEEP)}, []))
        self.assertEqual(first["own"], flat({
            "player": 5, "soldier": 70, "vehicle": 70, "seat": 0, "weapon": [72, GONE, GONE], "item": 3,
            "stamina": 0.75, "first_person": 1, "opening_angle": 1.25}))
        self.assertEqual(first["weapons"], ({72: {
            "network": read.NO_NAME, "template": "made_up_rifle", "parent": 70, "rounds": 29, "magazines": 4,
            "flags": 1, "fire_at_tick": 3210, "heat": 0.5, "deviation": 1.5, "zoom": 1}}, []))
        self.assertEqual(first["players"], ({5: flat({
            "name": "Recorder", "team": 2, "squad": 1, "flags": 0b1100010, "kit": 0, "spawn_group": 103,
            "spawn_at_tick": 0, "ping": 31, "soldier": 70, "vehicle": 70, "score": 14, "counts": [1, 2, 3, 4, 5, -6],
            "rank": 7})}, []))
        self.assertEqual(first["squads"], ({201: {"name": "Alpha", "locked": 1, "leader": 5, "spawn_group": 12}}, []))
        self.assertEqual(first["round"], {
            **flat({"status": 1, "begin": 0, "next_change": 12.5, "winner": 0, "victory": 0,
                    "tickets": [400, 380]}),
            "flags": [{"id": 103, "team": 2, "state": 1, "counter": 0.25}]})
        self.assertEqual(first["effects"], [flat({
            "object": 90, "template": "made_up_flash", "parent": 72,
            "place": [1, 0, 0, 0, 1, 0, 0, 0, 1, -412, 28.5, 301]})])
        self.assertEqual(first["sounds"], [flat({
            "file": "made/up/shot.wav", "sample": 2, "placed": 1, "place": [-412, 28.5, 301]})])
        self.assertEqual(first["display"], ({
            "MadeUpVariable": -29, "MadeUpText": "29 / 4", "MadeUpWideText": "29 \u2014 4"}, []))
        frame = flat({"place": [0, 0, 1, 0, 1, 0, -1, 0, 0, -412.5, 28.75, 300.75], "opening_angle": 1.25,
                      "aspect": 1.5, "near": 0.0625, "far": 800})
        self.assertEqual(first["frames"], [
            {"microseconds": 16667, **frame, "listed": 1, "drawn": [flat({
                "object": 71, "network": 512, "template": "made_up_jeep", "place": JEEP["place"]})]},
            {"microseconds": 33334, **frame, "listed": 0, "drawn": None}])

    def test_a_tick_holds_only_what_changed(self):
        second = list(read.ticks(self.whole))[1]
        changed, gone = second["objects"]
        self.assertEqual((list(changed), changed[70]["hit_points"], gone), ([70], 0, []))
        self.assertEqual([second[group] for group in ("weapons", "players", "squads", "display")],
                         [({}, [72]), ({}, [5]), ({}, [201]), ({}, ["MadeUpVariable", "MadeUpText", "MadeUpWideText"])])
        self.assertEqual((second["own"], second["round"], second["frames"]), (None, None, []))

        held = [{**state, "objects": dict(state["objects"])} for state in read.states(self.whole)][1]
        self.assertEqual(held["objects"][71], flat(JEEP))
        self.assertEqual(held["objects"][70]["place[11]"], 301)
        self.assertEqual((held["weapons"], held["players"]), ({}, {}))

    def test_a_whole_file_is_right(self):
        status, printed = self.run_reader("check", self.whole)
        self.assertEqual(status, 0, printed)
        self.assertIn("2 ticks, 3200 to 3202; every group read and every checksum right", printed)
        self.assertEqual(self.run_reader("compare", self.whole, self.write("again.record")), (0, "no difference\n"))

    def test_any_changed_byte_is_refused(self):
        for at in range(len(self.whole.read_bytes())):
            with self.subTest(byte=at), self.assertRaises(read.Damaged):
                list(read.ticks(self.damaged(at, 0x10)))

    def test_a_changed_byte_is_named_by_tick_and_field(self):
        # The hit points of the soldier: 87.5 is 00 00 AF 42, and stands once in the file.
        at = self.whole.read_bytes().index(b"\x00\x00\xaf\x42") + 2
        damaged = self.damaged(at, 0x01)
        status, printed = self.run_reader("check", damaged)
        self.assertEqual(status, 1)
        self.assertIn("tick 3200, objects: the checksum is wrong", printed)
        self.assertEqual(self.run_reader("compare", self.whole, damaged),
                         (1, "tick 3200: objects 0 70 hit_points: 87.5 != 87.0\n1 differences\n"))

    def test_another_value_in_the_client_is_named_by_tick_and_field(self):
        self.assertEqual(self.run_reader("compare", self.whole, self.write("other.record", "60")),
                         (1, "tick 3200: objects 0 70 hit_points: 87.5 != 60.0\n1 differences\n"))

    def test_a_cut_or_longer_file_is_refused(self):
        whole = self.whole.read_bytes()
        size = len(whole)
        for cut in (size - 1, size - 4, size - 5, 200, 11, 10, 9, 0):
            with self.subTest(cut=cut), self.assertRaises(read.Damaged):
                list(read.ticks(self.other_file(whole[:cut])))
        with self.assertRaises(read.Damaged):
            list(read.ticks(self.other_file(whole + b"\0")))

    def test_packets_are_compared_with_the_datagrams(self):
        def tap(*datagrams):
            path = self.folder / "tapped"
            path.write_bytes(b"".join(
                bytes([side]) + len(data).to_bytes(2, "little") + data for side, data in datagrams))
            return path

        head = b"\x1f" + bytes(8)
        whole = [(1, b"\x03not data"), (1, head + b"\x01\x00\xff"), (0, head + b"another"), (1, head)]
        status, printed = self.run_reader("packets", self.whole, tap(*whole))
        self.assertEqual(status, 0, printed)
        self.assertIn("received: 2 packets, 3 bytes, equal the datagrams on the network; 0 of its 2", printed)
        self.assertIn("sent: 0 packets, 0 bytes, equal the datagrams on the network; 1 of its 1", printed)

        other = [(1, head + b"\x01\x02\xff"), (1, head)]
        status, printed = self.run_reader("packets", self.whole, tap(*other))
        self.assertEqual(status, 1)
        self.assertIn("tick 3200: received 0: no such datagram passed", printed)
        # The same bytes from the client are not what the server sent.
        self.assertEqual(self.run_reader("packets", self.whole, tap((0, whole[1][1]), (1, head)))[0], 1)


if __name__ == "__main__":
    unittest.main()
