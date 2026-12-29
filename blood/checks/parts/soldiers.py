"""Soldier and weapon animation: every bone matrix, against the C++ client's own animation code.

The calls, scripts and comparison are blood/pkg/soldiers/check/check.py's. Only its build is replaced, to
compile one file at a time, and its comparison, to time each side. A recorded match in the recordings folder,
soldiers.bin, adds ten of its soldiers; Code/BloodBridge/check.sh --live makes one, named session.bin.
"""
import contextlib
import importlib.util
import io
import re
import subprocess
import sys
import time

import common

NAME = "soldiers"
DAMAGE = ("pkg/soldiers/math.blood", "let first: f32 = 1.0 - t", "let first: f32 = 1.0001 - t")
CHECK = common.REPO / "blood/pkg/soldiers/check"
NEEDED = (".con", ".tweak", ".inc", ".skinnedmesh", ".bundledmesh", ".ske", ".baf")


def load():
    sys.path.insert(0, str(CHECK))
    spec = importlib.util.spec_from_file_location("soldiers_check", CHECK / "check.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    sys.path.remove(str(CHECK))
    return module


def check(ctx, damaged):
    theirs = load()
    data = ctx.work / "soldier-data"
    if not data.exists():
        mounted = common.mounted_files(ctx.data)
        common.unpack(mounted, [p for p in mounted if p.startswith(("objects/", "factions/", "common/"))
                                and p.endswith(NEEDED)], data)
    oracle = ctx.work / "soldier-oracle"
    if not oracle.exists():
        engine = theirs.ENGINE
        ctx.cxx_compile([engine / s for s in theirs.SOURCES] + [CHECK / "oracle.cpp", CHECK / "aim.cpp", CHECK / "stubs.cpp"],
                        [*theirs.FLAGS, f"-include{engine}/Core/BuildConfig.h",
                         f"-include{engine}/Core/PlatformCompat.h", f"-I{engine}"], oracle,
                        link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"])
    ws = ctx.workspace("soldiers-damaged" if damaged else "soldiers", mutations=[DAMAGE] if damaged else [])
    seconds = {"engine": 0.0, "blood": 0.0, "poses": 0}

    def build(work):
        (work / "cpp").mkdir(parents=True, exist_ok=True)
        (work / "cpp/oracle").unlink(missing_ok=True)
        (work / "cpp/oracle").symlink_to(oracle)
        ctx.blood_build(ws, "soldiers_check.main", work / "check")

    def compare(data, work, name, calls):
        script, recorded = work / f"{name}.txt", work / f"{name}.bin"
        script.write_text("\n".join(calls) + "\n")
        started = time.monotonic()
        engine = subprocess.run([work / "cpp/oracle", data, script, recorded], capture_output=True, text=True)
        middle = time.monotonic()
        blood = subprocess.run([work / "check", "replay", data, script, recorded], capture_output=True, text=True)
        finished = time.monotonic()
        recorded.unlink(missing_ok=True)
        m = re.search(r"(\d+) poses, (\d+) numbers, (\d+) not bit-equal, largest difference (\S+)", blood.stdout)
        if engine.returncode or not m:
            print(f"  {name}: {engine.stderr[-300:]} {blood.stdout[-300:]} {blood.stderr[-300:]}")
            return None
        seconds["engine"] += middle - started
        seconds["blood"] += finished - middle
        seconds["poses"] += int(m[1])
        return int(m[1]), int(m[2]), int(m[3]), float(m[4])

    theirs.build, theirs.compare = build, compare
    out = ctx.work / ("soldiers-damaged-out" if damaged else "soldiers-out")
    printed = io.StringIO()
    recording = ctx.recordings / "soldiers.bin"
    followed = []
    if recording.exists():
        followed = [str(ctx.work / "soldiers.txt")]
        bridge = ctx.blood_build(ctx.workspace("soldiers-bridge"), "bridge_check.main", ctx.work / "soldiers-bridge")
        ctx.run([bridge, "soldiers", recording, followed[0]])
    argv, sys.argv = sys.argv, ["check.py", str(data), str(out), *followed]
    try:
        with contextlib.redirect_stdout(printed):
            theirs.main()
    except SystemExit:
        pass
    finally:
        sys.argv = argv
    text = printed.getvalue()
    groups = re.findall(r"(\d+) poses, (\d+) numbers, (\d+) not bit-equal", text)
    if len(groups) != 4 + len(followed):
        raise common.Failed(f"soldiers: the check did not finish: {text.strip()[-300:]}")
    numbers, unequal = (sum(int(g[i]) for g in groups) for i in (1, 2))
    note = "bone matrix numbers, bit for bit; time per pose, with loading and printing"
    note += "; ten soldiers of a recorded match among them" if followed else "; no recorded match, so only made-up aims"
    if "FAIL: everything the two teams" in text:
        unequal, note = unequal + 1, note + "; a file of the two teams was refused"
    poses = max(seconds["poses"], 1)
    return [common.Row(NAME, "functions", numbers, unequal, seconds["engine"] * 1e9 / poses,
                       seconds["blood"] * 1e9 / poses, note)]
