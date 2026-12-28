#!/usr/bin/env python3
"""Compares this package with the C++ client's own animation code, on the game's files.

    check.py <data> <work> [soldiers]

<data> holds the game's archives unpacked in lower case (objects/, factions/, shaders/).
<work> is an empty or earlier work folder outside the repository. Prints one line per check and
leaves with 1 when any of them fails. [soldiers] is what `bridge_check.main soldiers` writes for a recorded
match; with it, ten of its soldiers are followed too. BLOOD names the Blood tool, CXX the C++ compiler.
"""
import ctypes
import math
import os
import random
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import used

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
ENGINE = REPO / "Code/BF2"
SOURCES = [f"Animation/BoneAnimation/{n}.cpp" for n in (
    "AnimationManager AnimationSystem BoneAnimation BoneManager Bundle BundlePlayer CompressedAnim "
    "Skeleton TriggerManager Trigger ValueHolder").split()]
SOURCES += ["Game/Objects/Game/SoldierAnimation.cpp"]
SOURCES += [f"Math/{n}.cpp" for n in "Mat4Inverse Mat4 Quat Vec3".split()] + ["Platform/X87Transcendental.cpp"]
FLAGS = (
    "-std=gnu++14 -fpermissive -w -g -O1 -ffunction-sections -fdata-sections -fno-strict-aliasing "
    "-ffp-contract=off -fno-access-control -DDEDICATED=0 -DBF2_NATIVE_X87=1 -DBF2_PLATFORM_POSIX "
    "-D_LINUX -DBF2_LINUX_CLIENT=1 -DBF2_STATIC_PLUGINS=1 -D_ITERATOR_DEBUG_LEVEL=0").split()

COMMON = "objects/soldiers/common/animations/"
HELD = "objects/weapons/handheld/"
MTAR = HELD + "idfrif_mtar21mars/animations/"
OTHERS = [COMMON + "3p/3p_" + n for n in (
    "stand walkforward runforward sprint crouchstill crouchforward pronestill proneforward "
    "standtoprone standdie").split()]
OTHERS += [COMMON + "head/face_idle1"]
OTHERS += [MTAR + "3p/3p_mtar_" + n for n in "stand standfire reload pronereload".split()]
OWN = [MTAR + "1p/1p_mtar_" + n for n in "stand fire reload sprint deploy".split()]


def build(work):
    objects = []
    jobs = []
    (work / "cpp").mkdir(parents=True, exist_ok=True)
    for source in [ENGINE / s for s in SOURCES] + [HERE / "oracle.cpp", HERE / "aim.cpp", HERE / "stubs.cpp"]:
        out = work / "cpp" / (source.stem + ".o")
        objects.append(str(out))
        jobs.append([os.environ.get("CXX", "g++"), *FLAGS, f"-include{ENGINE}/Core/BuildConfig.h",
                     f"-include{ENGINE}/Core/PlatformCompat.h", f"-I{ENGINE}", "-c", str(source), "-o", str(out)])
    with ThreadPoolExecutor(8) as pool:
        for job, r in zip(jobs, pool.map(lambda j: subprocess.run(j, capture_output=True, text=True), jobs)):
            if r.returncode:
                sys.exit(f"{job[-3]}: {r.stderr[:2000]}")
    # Parts of these files call engine code that is left out; a check that reached it would crash.
    link = [os.environ.get("CXX", "g++"), "-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-no-pie",
            *objects, "-o", str(work / "cpp/oracle")]
    subprocess.run(link, check=True, capture_output=True)
    subprocess.run([os.environ.get("BLOOD", "blood"), "build", "soldiers_check.main", "-o", str(work / "check")],
                   cwd=REPO / "blood", check=True, capture_output=True)


def seconds(data, path):
    d = (data / (path + ".baf")).read_bytes()
    bones = struct.unpack_from("<H", d, 4)[0]
    return struct.unpack_from("<I", d, 6 + 2 * bones)[0] / 24


def singles(data, own):
    calls = [f"ske {COMMON}{'1p' if own else '3p'}_setup.ske"]
    for i, path in enumerate(OWN if own else OTHERS):
        calls.append(f"anim {path}.baf {i % 2} -1 0")
        for part in (0.0, 0.013, 0.1, 0.237, 0.5, 0.61, 0.75, 0.99, 1.0, 1.3):
            calls += ["rest", f"stage 1 {i} {part * seconds(data, path):.6f} 0 1 -1 0", "settle 1", "out"]
    return calls


def blends():
    r = random.Random(5)
    calls = [f"ske {COMMON}3p_setup.ske"] + [f"anim {p}.baf 1 -1 0" for p in OTHERS]
    calls += [f"anim {OTHERS[12]}.baf 0 {base} 0" for base in (0, 2, 11, 14)]
    count = len(calls) - 1
    for k in range(400):
        if k % 7 == 0:
            calls.append("rest")
        for _ in range(r.randint(1, 6)):
            a = r.randrange(count)
            b = r.randrange(count) if r.random() < 0.5 else -1
            weight = r.choice([1, 1.5, 0.3, 0.77, 0.05, -1, r.random()])
            calls.append(f"stage {weight:.5f} {a} {r.uniform(-1, 4):.6f} {r.random():.6f} "
                         f"{r.choice([1, 1, 0.6, 0.9999])} {b} {r.uniform(0, 3):.6f}")
        calls += [f"settle {r.choice([1, 1, 0.4, 0.93])}", "out"]
    return calls


def play(script, seed, frames=400):
    """A soldier walking, turning, changing stance, firing, reloading and dying at random."""
    r = random.Random(seed)
    person = "1p" if "1p.inc" in script else "3p"
    calls = [f"ske {COMMON}{person}_setup.ske", f"holders {COMMON}valueholders.inc",
             f"system {COMMON}animationsystem{person}.inc", f"system {script}", "ready"]
    way, speed, look, held = (0, 0), 0, 0, 0
    for k in range(frames):
        dt = r.choice([1 / 60, 1 / 30, 1 / 60, 0.05, 0.1]) if k % 50 else 0.5
        if r.random() < 0.08:
            a = r.random() * 2 * math.pi if r.random() < 0.5 else r.randrange(4) * math.pi / 2
            speed = r.choice([0, 0, 0.7, 1.5, 1.7, 3.9, 3.9, 6.3])
            way = (math.sin(a), math.cos(a)) if speed else (0, 0)
            look = r.choice([0, 0, 0, -3, 3, -1.5, 1.2])
        if r.random() < 0.02:
            calls.append(f"pose 0 {r.choice([0, 0, 1, 2, 3])}")
        if r.random() < 0.05:
            calls.append(f"once 1 {r.choice([1, 1, 2, 8])}")
        if r.random() < 0.03:
            calls.append(f"release 1 {held}" if held else f"hold 1 {(held := r.choice([4, 1]))}")
            held = 0 if calls[-1].startswith("release") else held
        calls += [f"move 0 {dt:.6f} {way[0]:.6f} 0 {way[1]:.6f} {speed} 0 {look} 0", "lead 0 1 1", "sync 1 0",
                  f"step 1 {dt:.6f}", f"step 0 {dt:.6f}"]
        if k == frames - 60:
            calls.append("play 0 die 0")
        if k == frames - 30:
            calls.append("play 0 standDie 1")
        calls += ["apply 0 0", "apply 1 0", "apply 0 1", "out"]
    return calls


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def real(text):
    return struct.unpack("<f", struct.pack("<I", int(text)))[0]


def pitch(upward):
    """The pitch the engine works out for a view that points this far up, as the server sends it."""
    libm = ctypes.CDLL("libm.so.6")
    libm.asinf.restype, libm.asinf.argtypes = ctypes.c_float, [ctypes.c_float]
    return bits(libm.asinf(upward) * struct.unpack("<f", struct.pack("<f", -57.295776))[0])


def aims():
    """Every bend from straight up to straight down, standing, crouching and lying. A swimmer's bend is 0, which the server sends."""
    calls = [f"ske {COMMON}3p_setup.ske"] + [f"anim {p}.baf 1 -1 0" for p in OTHERS]
    for stance in range(3):
        for k in range(-50, 51):
            calls += ["rest", f"stage 1 {(k + 50) % len(OTHERS)} 0.3 0 1 -1 0", "settle 1", f"aim {pitch(k / 50)} {stance}"]
    return calls


def recorded_soldiers(data, path, count=10, ticks=600):
    """The calls for the soldiers of a recorded match who turn their view the most, one list for each.

    Each is followed while he lives and holds one weapon, through that weapon's own scripts.
    """
    objects, _ = used.templates(data)
    runs, last = [], {}
    for line in Path(path).read_text().splitlines():
        f = line.split()
        tick, who, weapon = int(f[0]), f[1], f[7]
        script = objects.get(weapon.lower(), {}).get("animationsystem3p")
        if real(f[12]) <= 0 or not script:
            last.pop(who, None)
            continue
        run = last.get(who)
        if not run or run["weapon"] != weapon or not 0 < tick - run["rows"][-1][0] < 30:
            run = last[who] = {"who": who, "weapon": weapon, "script": script, "rows": []}
            runs.append(run)
        if len(run["rows"]) < ticks:
            run["rows"].append((tick, f))
    best = {}
    for run in runs:
        run["aims"] = len({f[8] for _, f in run["rows"]})
        if run["aims"] > best.get(run["who"], {"aims": 1})["aims"]:
            best[run["who"]] = run
    chosen = sorted(best.values(), key=lambda run: -run["aims"])[:count]
    return {f"{run['who']}-{run['weapon']}": follow(run) for run in chosen}


def follow(run):
    calls = [f"ske {COMMON}3p_setup.ske", f"holders {COMMON}valueholders.inc", f"system {COMMON}animationsystem3p.inc",
             f"system {run['script']}", "ready"]
    before, old = None, 0
    for tick, f in run["rows"]:
        x, z, yaw, flags = real(f[2]), real(f[4]), real(f[11]), int(f[10])
        dt = (tick - before[0]) / 30 if before else 1 / 30
        east, north = ((x - before[1]) / dt, (z - before[2]) / dt) if before else (0, 0)
        turned = (yaw - before[3] + 180) % 360 - 180 if before else 0
        speed = math.hypot(east, north)
        sine, cosine = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
        way = ((east * cosine - north * sine) / speed, (east * sine + north * cosine) / speed) if speed else (0, 0)
        stance = 2 if flags & 4 else 1 if flags & 2 else 0
        calls.append(f"pose 0 {stance}")
        if flags & 8 and not old & 8:
            calls.append("once 1 2")
        calls.append("hold 1 1" if flags & 1 else "release 1 1")
        calls.append("hold 1 4" if f[9] != "0" else "release 1 4")
        calls += [f"move 0 {dt:.6f} {way[0]:.6f} 0 {way[1]:.6f} {speed:.6f} 0 {turned / dt * 0.01:.6f} 0", "lead 0 1 1", "sync 1 0",
                  f"step 1 {dt:.6f}", f"step 0 {dt:.6f}", "apply 0 0", "apply 1 0", "apply 0 1", f"aim {f[8]} {stance}"]
        before, old = (tick, x, z, yaw), flags
    return calls


def compare(data, work, name, calls):
    """Poses, numbers, numbers that differ, and the largest difference."""
    script = work / f"{name}.txt"
    recorded = work / f"{name}.bin"
    script.write_text("\n".join(calls) + "\n")
    theirs = subprocess.run([work / "cpp/oracle", data, script, recorded], capture_output=True, text=True)
    ours = subprocess.run([work / "check", "replay", data, script, recorded], capture_output=True, text=True)
    recorded.unlink(missing_ok=True)
    m = re.search(r"(\d+) poses, (\d+) numbers, (\d+) not bit-equal, largest difference (\S+)", ours.stdout)
    if theirs.returncode or not m:
        print(f"  {name}: {theirs.stderr[-300:]} {ours.stdout[-300:]} {ours.stderr[-300:]}")
        return None
    return int(m[1]), int(m[2]), int(m[3]), float(m[4])


def main():
    data, work = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    work.mkdir(parents=True, exist_ok=True)
    build(work)
    files = used.gaza_2(data)
    scripts = [path for kind, path in files if kind == "moves" and path.startswith("objects/weapons")]
    groups = {
        "20 animations at 10 times": {"others": singles(data, False), "own": singles(data, True)},
        "mixes, fades and first bones": {"blends": blends()},
        f"{len(scripts)} weapon scripts in play": {f"play{i}": play(s, 100 + i) for i, s in enumerate(scripts)},
        "the upper body following 303 aims": {"aims": aims()},
    }
    if len(sys.argv) > 3:
        followed = recorded_soldiers(data, sys.argv[3])
        groups[f"{len(followed)} soldiers of a recorded match with their weapons and aim"] = followed
    failed = False
    for title, group in groups.items():
        with ThreadPoolExecutor(8) as pool:
            results = list(pool.map(lambda n: compare(data, work, n, group[n]), group))
        good = [r for r in results if r]
        poses, numbers, unequal = (sum(r[c] for r in good) for c in range(3))
        ok = len(good) == len(results) and unequal == 0 and numbers > 0
        failed |= not ok
        print(f"{'pass' if ok else 'FAIL'}: {title}: {poses} poses, {numbers} numbers, {unequal} not bit-equal, "
              f"largest difference {max((r[3] for r in good), default=0)}")
    (work / "gaza_2.txt").write_text("\n".join(f"{k} {p}" for k, p in files) + "\n")
    r = subprocess.run([work / "check", "open", data, work / "gaza_2.txt"], capture_output=True, text=True)
    failed |= r.returncode != 0
    print(f"{'FAIL' if r.returncode else 'pass'}: everything the two teams of gaza_2 use: {r.stdout.strip()}{r.stderr[-300:]}")
    sys.exit(failed)


if __name__ == "__main__":
    main()
