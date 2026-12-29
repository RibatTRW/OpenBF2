#!/usr/bin/env python3
"""Shows that compare.py can fail: breaks one line of the package at a time and expects a difference.

    BLOOD=<blood> python3 broken.py ORACLE --work FOLDER

Each line stands for one behaviour. The copies are made and built in FOLDER; the package is not touched.
"""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent

# What breaks, the file, the line's text, what it becomes, and the script that has to notice.
BROKEN = [
    ("bits after a field keep their value", "bits", "| (last_mask & before)).to_u8()", ").to_u8()", "bits"),
    ("reading past the end", "bits", "    if end > s.high {\n        s.error = true\n        s.code = OVER_READ\n        return false\n    }\n    let stop",
     "    if end > s.size * 8 {\n        s.error = true\n        s.code = OVER_READ\n        return false\n    }\n    let stop", "bits"),
    ("raw floats for far vectors", "bits", "const NORMAL_WIDTHS: [u32; 4] = [32, 20, 16, 12]", "const NORMAL_WIDTHS: [u32; 4] = [32, 21, 16, 12]", "bits"),
    ("the sign of a turn's angle", "bits", "let around = shrink_angle(Trig.atan2f(v.y, v.x) / PI, bits)", "let around = shrink_angle(Trig.atan2f(v.x, v.y) / PI, bits)", "bits"),
    ("a limit below the stream's size", "bits", "(if s.limit != 0 { s.limit } else { s.size * 8 }) - s.write_at", "s.size * 8 - s.write_at", "bits"),
    ("near vectors take fewer bits", "bits", "const FINE_WIDTHS: [u32; 7] = [28, 24, 20, 16, 12, 10, 8]", "const FINE_WIDTHS: [u32; 7] = [28, 24, 20, 16, 12, 10, 9]", "bits"),
    ("near vectors of the high kind", "bits", "const HIGH_WIDTHS: [u32; 4] = [32, 12, 10, 8]", "const HIGH_WIDTHS: [u32; 4] = [32, 12, 11, 8]", "bits"),
    ("the sign of w", "bits", "if v.w < 0.0 { 1 } else { 0 }", "if v.w < 0.0 { 0 } else { 1 }", "bits"),
    ("a turn too long is brought to length 1", "bits", "let v = normal_turn(q)\n    write_part(mut s, v.w, bits, true)", "let v = q\n    write_part(mut s, v.w, bits, true)", "bits"),
    ("wide numbers are rounded once", "bits", "if rest * 2 > under ||", "if rest > under ||", "bits"),
    ("a button is pressed above a half", "actions", "!(input.value[i] > 0.5)", "!(input.value[i] >= 0.5)", "actions"),
    ("the axes are hundredths", "actions", "let scaled = v * 100.0", "let scaled = v * 100.1", "actions"),
    ("each packet repeats three actions", "actions", "m.last[1] = m.last[2]", "m.last[1] = a", "actions"),
    ("an old action is taken once", "actions", "if a.index > m.highest {", "if a.index >= m.highest {", "actions"),
    ("a part that does not fit says so", "actions", "    s.clear_error()\n    let _ = s.put(0, 1)", "    s.clear_error()\n    let _ = s.put(1, 1)", "actions"),
    ("three requests a third of the wait apart", "client", "> wait_ms / 3 {", "> wait_ms / 2 {", "client"),
    ("the clock follows the server's", "client", "c.time_base += theirs.to_i32() - c.time()", "c.time_base = theirs.to_i32()", "client"),
    ("quick round trips set the clock", "client", "c.low_trip = sorted[10]", "c.low_trip = sorted[11]", "client"),
    ("pings every three seconds once the clock is set", "client", "const PING_EVERY: u32 = 3000", "const PING_EVERY: u32 = 2900", "client"),
    ("silence is noticed after ten seconds", "client", "timeout_ms: 10000", "timeout_ms: 20000", "client"),
    ("a packet that came before is not taken", "client", "if counts.local == c.link.remote || far > 31 { return NOT_WANTED }", "if far > 31 { return NOT_WANTED }", "damage"),
    ("256 packets wait at most", "client", "if c.link.incoming.count >= 256 {", "if c.link.incoming.count >= 255 {", "client"),
    ("the server's last words are kept", "client", "    c.farewell = words\n", "", "client"),
    ("the reason for being let go is given out", "client", "    c.tell(reason)\n", "", "client"),
    ("every message counts as heard", "client", "        c.link.heard_ms = c.packet.at_ms\n", "", "client"),
    ("the server's clock is asked in every ping", "client", "if c.answer_ping(theirs_ms) != OK {", "if c.answer_ping(0) != OK {", "client"),
    ("a leaving client says so three times", "client", "for i in 0..3 {", "for i in 0..2 {", "client"),
    ("missing packets are marked", "connection", "k.arrived = shifted(k.arrived, missing - 1)", "k.arrived = shifted(k.arrived, missing)", "client"),
    ("lost packets are counted", "connection", "if !came { k.lost_out += 1 }", "if came { k.lost_out += 1 }", "client"),
    ("30 unanswered packets stop the sending", "connection", "if ahead(slot.sequence, k.seen) > 30 {", "if ahead(slot.sequence, k.seen) > 29 {", "client"),
    ("a server that confirms too much is left", "connection", "    k.answered <= k.sent\n", "    true\n", "damage"),
    ("traffic is measured every half second", "connection", "if passed <= 499 { return }", "if passed <= 520 { return }", "client"),
    ("the speeds a player can choose", "sender", "Speed { rate: 30, size: 160 }\n", "Speed { rate: 30, size: 170 }\n", "client"),
    ("the mean round trip", "sender", "if before > t {", "if before >= t {", "client"),
    ("the wait between two packets", "sender", "s.timer = 1.0 / s.rate.to_f32()", "s.timer = 1.0 / 20.0", "client"),
    ("a full queue holds the packet back", "sender", "if answer == FULL { s.stuck = true }", "if answer == FULL { s.stuck = false }", "client"),
    ("a stream that grows loses what it held", "streams", "m.set_room(if m.room() >= n { 2 * m.room() } else { m.room() + 2 * n })", "m.set_room(m.room() + 2 * n)", "memory"),
    ("the shipped sign mistake when seeking from the end", "streams", "m.at = m.size - by.to_u32()", "m.at = (m.size.to_i32() + by).to_u32()", "memory"),
    ("texts of a million bytes are refused", "streams", "if n >= 1_000_000 { return .None }", "if n >= 10 { return .None }", "memory"),
]


def one(job):
    i, (what, file, old, new, part), oracle, blood, work, seeds = job
    ws = work / f"copy-{i}"
    shutil.rmtree(ws, ignore_errors=True)
    shutil.copytree(HERE.parent, ws / "pkg/net", ignore=shutil.ignore_patterns("check", ".blood"))
    shutil.copytree(HERE.parents[2] / "apps/net_check", ws / "apps/net_check")
    (ws / "workspace.blood").write_text('Workspace { members: ["apps/*", "pkg/*"] }\n')
    path = ws / f"pkg/net/{file}.blood"
    text = path.read_text()
    if text.count(old) != 1:
        return what, f"STALE: its line occurs {text.count(old)} times"
    path.write_text(text.replace(old, new))
    r = subprocess.run([blood, "build", "net_check.main", "-o", str(ws / "net")], cwd=ws, capture_output=True, text=True)
    if r.returncode:
        return what, "DOES NOT BUILD: " + (r.stderr or r.stdout)[:300]
    r = subprocess.run([sys.executable, str(HERE / "compare.py"), oracle, str(ws / "net"), "--parts", part, "--jobs", "1",
                        "--seeds", str(seeds), "--work", str(ws / "scripts")], capture_output=True, text=True)
    said = r.stdout.strip().split("\n")
    if r.returncode != 1:
        return what, "MISSED: " + said[-1]
    shutil.rmtree(ws)
    return what, "caught: " + said[0][:150]


def main():
    a = argparse.ArgumentParser()
    a.add_argument("oracle")
    a.add_argument("--work", type=pathlib.Path, required=True)
    a.add_argument("--blood", default=os.environ.get("BLOOD", "blood"))
    a.add_argument("--seeds", type=int, default=4)
    a.add_argument("--jobs", type=int, default=4)
    a.add_argument("--share", default="1/1", help="which part of the lines to break, as 2/3 for the second third")
    a = a.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    share, shares = map(int, a.share.split("/"))
    jobs = [(i, b, os.path.abspath(a.oracle), a.blood, a.work.resolve(), a.seeds) for i, b in enumerate(BROKEN)
            if i % shares == share - 1]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for what, answer in pool.map(one, jobs):
            failed += not answer.startswith("caught")
            print(f"{what}: {answer}", flush=True)
    print(f"{len(jobs) - failed} of {len(jobs)} broken lines were caught")
    return failed != 0


if __name__ == "__main__":
    sys.exit(main())
