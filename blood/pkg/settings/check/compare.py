#!/usr/bin/env python3
"""Compare the Blood settings port with the C++ client settings classes.

For each profile the C++ oracle loads the profile copy and writes oracle.txt plus the
files saveCurrentProfile writes. The Blood checker loads the original profile and writes
blood.txt plus its saved files. The script compares both, then overlays Blood's saved
files onto a fresh copy and asks the oracle to load them again (save/read-back).
"""
import argparse
import difflib
import os
import shutil
import subprocess
import sys
import time


def normalized(text):
    """The awards-check date is the load time; accept any value near the current clock."""
    out = []
    for line in text.splitlines(True):
        if line.startswith("GeneralSettings.setLastAwardsCheckDate "):
            value = line.strip().split()[-1]
            if abs(int(value) - int(time.time())) <= 15:
                line = "GeneralSettings.setLastAwardsCheckDate <now>\n"
        out.append(line)
    return "".join(out)


def login_counted(text, name):
    """A named profile login increments numTimesLoggedIn on the next load."""
    if name.lower() == "default":
        return text
    out = []
    for line in text.splitlines(True):
        if line.startswith("numTimesLoggedIn="):
            line = "numTimesLoggedIn=%d\n" % (int(line.strip().split("=")[1]) + 1)
        out.append(line)
    return "".join(out)


def run(cmd, env=None, cwd=None):
    p = subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, text=True)
    return p.returncode, p.stdout, p.stderr


def diff_text(a, b, limit=80):
    lines = list(difflib.unified_diff(a.splitlines(True), b.splitlines(True),
                                      "oracle", "blood", n=1))
    return "".join(lines[:limit])


def compare_text(label, a, b):
    if a == b:
        print(f"ok   {label}")
        return True
    print(f"DIFF {label}")
    print(diff_text(a, b))
    return False


def compare_profiles(name, data_dir, work, oracle, blood_bin):
    ok = True
    run_dir = os.path.join(work, name)
    shutil.rmtree(run_dir, ignore_errors=True)
    os.makedirs(os.path.join(run_dir, "out"))
    oroot = os.path.join(run_dir, "oracle-root")
    profiles = os.path.join(oroot, "OpenBF2")
    os.makedirs(profiles)
    shutil.copytree(data_dir, os.path.join(profiles, "Profiles"))

    env = dict(os.environ, XDG_DATA_HOME=oroot)
    rc, out, err = run([oracle, "profile", name, os.path.join(run_dir, "out")], env=env)
    if rc != 0:
        print(f"FAIL oracle rc={rc}\n{err}")
        return False
    oracle_txt = open(os.path.join(run_dir, "out", "oracle.txt"), encoding="utf-8").read()

    bout = os.path.join(run_dir, "blood")
    os.makedirs(bout)
    rc, out, err = run([blood_bin, "dump", data_dir, name, bout])
    if rc != 0:
        print(f"FAIL blood rc={rc}\n{err}")
        return False
    blood_txt = open(os.path.join(bout, "blood.txt"), encoding="utf-8").read()
    ok &= compare_text(f"{name}: loaded values", normalized(oracle_txt), normalized(blood_txt))

    oracle_profiles = os.path.join(profiles, "Profiles")
    blood_saved = os.path.join(bout, "saved")
    files = [
        "Global.con",
        f"{name}/Profile.con",
        f"{name}/General.con",
        f"{name}/Audio.con",
        f"{name}/Video.con",
        f"{name}/Controls.con",
        "Default/Audio.con",
        "Default/Video.con",
        f"{name}/DemoBookmarks.con",
        f"{name}/mapList.con",
    ]
    for rel in files:
        op = os.path.join(oracle_profiles, rel)
        bp = os.path.join(blood_saved, rel)
        if not os.path.exists(op) and not os.path.exists(bp):
            continue
        if not os.path.exists(op):
            print(f"only-blood {rel}")
            ok = False
            continue
        if not os.path.exists(bp):
            print(f"only-oracle {rel}")
            ok = False
            continue
        oa = normalized(open(op, encoding="utf-8", errors="replace").read())
        ba = normalized(open(bp, encoding="utf-8", errors="replace").read())
        ok &= compare_text(f"{name}: saved {rel}", oa, ba)

    # Overlay Blood's saved files onto a fresh copy and load them through the C++ client.
    rroot = os.path.join(run_dir, "reload-root")
    rprof = os.path.join(rroot, "OpenBF2")
    os.makedirs(rprof)
    shutil.copytree(data_dir, os.path.join(rprof, "Profiles"))
    saved = os.path.join(blood_saved, "Global.con")
    if os.path.exists(saved):
        shutil.copyfile(saved, os.path.join(rprof, "Profiles", "Global.con"))
    for sub in (name, "Default"):
        src = os.path.join(blood_saved, sub)
        if not os.path.isdir(src):
            continue
        dst = os.path.join(rprof, "Profiles", sub)
        os.makedirs(dst, exist_ok=True)
        for f in os.listdir(src):
            shutil.copyfile(os.path.join(src, f), os.path.join(dst, f))
    os.makedirs(os.path.join(run_dir, "out2"))
    env2 = dict(os.environ, XDG_DATA_HOME=rroot)
    rc, out, err = run([oracle, "profile", name, os.path.join(run_dir, "out2")], env=env2)
    if rc != 0:
        print(f"FAIL oracle reload rc={rc}\n{err}")
        return False
    reloaded = open(os.path.join(run_dir, "out2", "oracle.txt"), encoding="utf-8").read()
    expected = login_counted(oracle_txt, name)
    ok &= compare_text(f"{name}: oracle reads Blood saves", normalized(expected), normalized(reloaded))
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--oracle", required=True)
    ap.add_argument("--blood-bin", required=True)
    ap.add_argument("--profiles", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--name", action="append", default=[])
    ap.add_argument("--controls", action="append", default=[])
    args = ap.parse_args()
    names = args.name or ["0001", "Default"]
    all_ok = True
    for name in names:
        print(f"== profile {name} ==")
        all_ok &= compare_profiles(name, args.profiles, args.work, args.oracle, args.blood_bin)
    for path in args.controls:
        print(f"== controls {path} ==")
        os.makedirs(args.work, exist_ok=True)
        oout = os.path.join(args.work, "oracle-controls.txt")
        bout = os.path.join(args.work, "blood-controls.txt")
        rc, _, err = run([args.oracle, "controls", path, oout])
        if rc != 0:
            print(f"FAIL oracle controls rc={rc}\n{err}")
            all_ok = False
            continue
        rc, _, err = run([args.blood_bin, "controls", path, bout])
        if rc != 0:
            print(f"FAIL blood controls rc={rc}\n{err}")
            all_ok = False
            continue
        oa = open(oout, encoding="utf-8").read()
        ba = open(bout, encoding="utf-8").read()
        all_ok &= compare_text(os.path.basename(path), oa, ba)
    print("PASS" if all_ok else "FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
