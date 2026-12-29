#!/usr/bin/env python3
"""Compare the Blood settings port with the C++ client settings classes.

Each run allocates a fresh private directory under --work. Profiles are copied there; the
C++ oracle loads them first, then Blood loads the same inputs with the oracle's exact clock
value, so saved bytes and reloaded values compare without time normalization. Difference
output names field keys only, never their values, so private fields stay out of logs.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile


def check_name(name):
    if not name or name in (".", "..") or "/" in name or "\\" in name:
        raise SystemExit(f"invalid profile name: {name!r}")


def run(cmd, env=None, cwd=None):
    p = subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, text=True)
    return p.returncode, p.stdout, p.stderr


def line_key(line):
    s = line.strip()
    if "=" in s:
        return s.split("=", 1)[0]
    return s.split(" ", 1)[0]


def is_private_key(key):
    k = key.lower()
    for word in ("email", "password", "bookmark", "addserverhistory", "addfavouriteserver",
                 "playervoh", "setname", "setnick", "setgamespynick", "defaultuser", "nameprefix",
                 "name=", "nick=", "gamespynick="):
        if word in k:
            return True
    return False


def compare_bytes(label, a, b):
    if a == b:
        print(f"ok   {label}")
        return True
    try:
        al = a.decode("utf-8", "replace").splitlines()
        bl = b.decode("utf-8", "replace").splitlines()
        lines = [i + 1 for i in range(max(len(al), len(bl)))
                 if (al[i] if i < len(al) else "") != (bl[i] if i < len(bl) else "")]
        shown = ", ".join(str(n) for n in lines[:12])
        more = "" if len(lines) <= 12 else f" (+{len(lines) - 12} more)"
        print(f"DIFF {label}: lines {shown}{more}")
    except Exception:
        print(f"DIFF {label}: bytes differ")
    return False


def normalized_generation(data):
    keep = []
    for line in data.decode("utf-8", "replace").splitlines():
        if line.startswith("GeneralSettings.setLastAwardsCheckDate "):
            continue
        if line.startswith("LocalProfile.setNumTimesLoggedIn "):
            continue
        if line.startswith("ControlMap.setAxisScale "):
            # The client writes an axis enum as a number and reads a numeric token back as
            # IDAxis_0 (InputEnums operator>>), so every reload moves that token to 0.
            parts = line.split()
            if len(parts) >= 3:
                line = " ".join(["ControlMap.setAxisScale", "<axis>"] + parts[2:])
        keep.append(line)
    return "\n".join(keep).encode("utf-8")


def inventory_lines(text):
    rows = []
    for raw in text.decode("utf-8", "replace").splitlines():
        if raw and not raw.startswith("none"):
            rows.append(raw.split("|"))
    return rows


def check_inventory(root, work, oracle, blood_bin):
    cdir = tempfile.mkdtemp(prefix="inventory-", dir=work)
    try:
        oout = os.path.join(cdir, "oracle-inventory.txt")
        bout = os.path.join(cdir, "blood-inventory.txt")
        rc, _, err = run([oracle, "inventory", root, oout])
        if rc != 0:
            print(f"FAIL oracle inventory rc={rc}")
            return False, None
        rc, _, err = run([blood_bin, "inventory", root, bout])
        if rc != 0:
            print(f"FAIL blood inventory rc={rc}")
            return False, None
        ob = read_bytes(oout)
        bb = read_bytes(bout)
        ok = compare_bytes(f"inventory {os.path.basename(root)}", ob, bb)
        return ok, inventory_lines(ob)
    finally:
        shutil.rmtree(cdir, ignore_errors=True)


def maplist_script(rows, mod_path):
    maps = []
    modes = {}
    for r in rows:
        if r[0] == "map" and len(r) >= 3:
            maps.append((r[1], r[2]))
    if not maps:
        return None
    target_mod = mod_path.lower()
    picked = None
    for m, p in maps:
        if m.lower() == target_mod:
            picked = (m, p)
            break
    if picked is None:
        picked = maps[0]
    for r in rows:
        if r[0] == "mapmode" and len(r) >= 4 and r[1].lower() == picked[0].lower() and r[2].lower() == picked[1].lower():
            modes.setdefault(picked[1], []).append(r[3])
    mode_list = modes.get(picked[1]) or []
    if not mode_list:
        return None
    map_name = picked[1]
    mode = mode_list[0]
    lines = [
        f'maplist.append "{map_name}" "{mode}" 16',
        f'maplist.append "{map_name}" "{mode}" 32',
        f'maplist.append "no_such_map_for_check" "{mode}" 16',
        f'maplist.insert 0 "{map_name}" "{mode}" 8',
        'maplist.remove 1',
        f'maplist.append "{map_name}" "no_such_mode_for_check" 16',
    ]
    return "\n".join(lines) + "\n"


def check_maplist(root, mod_path, rows, work, oracle, blood_bin):
    script = maplist_script(rows, mod_path)
    if script is None:
        print(f"SKIP maplist {os.path.basename(root)} {mod_path}: no inventory map/mode")
        return True
    cdir = tempfile.mkdtemp(prefix="maplist-", dir=work)
    try:
        sfile = os.path.join(cdir, "maplist.con")
        with open(sfile, "w", encoding="utf-8", newline="\n") as f:
            f.write(script)
        oout = os.path.join(cdir, "oracle-maplist.txt")
        bout = os.path.join(cdir, "blood-maplist.txt")
        rc, _, err = run([oracle, "maplist", root, mod_path, sfile, oout])
        if rc != 0:
            print(f"FAIL oracle maplist rc={rc}")
            return False
        rc, _, err = run([blood_bin, "maplist", root, mod_path, sfile, bout])
        if rc != 0:
            print(f"FAIL blood maplist rc={rc}")
            return False
        return compare_bytes(f"maplist {os.path.basename(root)} {mod_path}",
                             read_bytes(oout), read_bytes(bout))
    finally:
        shutil.rmtree(cdir, ignore_errors=True)


def saved_bytes(path):
    if not os.path.exists(path):
        return b""
    return read_bytes(path)


def read_bytes(path):
    with open(path, "rb") as f:
        return f.read()


def awards_value(text):
    for line in text.decode("utf-8", "replace").splitlines():
        if line.startswith("GeneralSettings.setLastAwardsCheckDate "):
            return line.split()[1]
    raise SystemExit("oracle output has no awards date")


def login_count(text):
    for line in text.decode("utf-8", "replace").splitlines():
        if line.startswith("numTimesLoggedIn="):
            return int(line.strip().split("=", 1)[1])
    raise SystemExit("profile output has no login count")


def check_login_increment(label, initial, reloaded, named):
    want = login_count(initial) + (1 if named else 0)
    got = login_count(reloaded)
    if got != want:
        print(f"DIFF {label}: fields numTimesLoggedIn")
        return False
    print(f"ok   {label}")
    return True


def compare_profiles(name, data_dir, work, oracle, blood_bin):
    check_name(name)
    run_dir = tempfile.mkdtemp(prefix=f"profile-{name}-", dir=work)
    try:
        out_dir = os.path.join(run_dir, "out")
        os.makedirs(out_dir)
        oroot = os.path.join(run_dir, "oracle-root")
        profiles = os.path.join(oroot, "OpenBF2", "Profiles")
        os.makedirs(profiles)
        shutil.copytree(data_dir, profiles, dirs_exist_ok=True)
        env = dict(os.environ, XDG_DATA_HOME=oroot)
        rc, _, err = run([oracle, "profile", oroot, name, out_dir], env=env)
        if rc != 0:
            print(f"FAIL oracle rc={rc}")
            return False
        oracle_txt = read_bytes(os.path.join(out_dir, "oracle.txt"))
        now = awards_value(oracle_txt)

        bout = os.path.join(run_dir, "blood")
        os.makedirs(bout)
        rc, _, err = run([blood_bin, "dump", data_dir, name, bout, now])
        if rc != 0:
            print(f"FAIL blood rc={rc}")
            return False
        blood_txt = read_bytes(os.path.join(bout, "blood.txt"))
        ok = compare_bytes(f"{name}: loaded values", oracle_txt, blood_txt)

        named = name.lower() != "default"
        files = ["Global.con", f"{name}/Profile.con", f"{name}/Audio.con", f"{name}/Video.con"]
        if not named:
            pass
        else:
            files += [f"{name}/General.con", f"{name}/Controls.con", "Default/Audio.con",
                      "Default/Video.con", f"{name}/DemoBookmarks.con", f"{name}/mapList.con"]
        for rel in files:
            op = os.path.join(profiles, rel)
            bp = os.path.join(bout, "saved", rel)
            if rel.endswith("DemoBookmarks.con"):
                ok &= compare_bytes(f"{name}: saved {rel}", saved_bytes(op), saved_bytes(bp))
                continue
            if not os.path.exists(op) or not os.path.exists(bp):
                print(f"DIFF {name}: saved {rel} missing (oracle={os.path.exists(op)} blood={os.path.exists(bp)})")
                ok = False
                continue
            ok &= compare_bytes(f"{name}: saved {rel}", read_bytes(op), read_bytes(bp))

        # Reload only Blood's saved files, with no original profile files behind them. Each
        # reader gets its own copy because loading saves the profile back into the folder.
        saved = os.path.join(bout, "saved")

        def fresh_reload_profiles(tag):
            root = os.path.join(run_dir, f"reload-{tag}")
            profiles_copy = os.path.join(root, "OpenBF2", "Profiles")
            os.makedirs(profiles_copy)
            for dirpath, _d, filenames in os.walk(saved):
                for fn in filenames:
                    src = os.path.join(dirpath, fn)
                    rel = os.path.relpath(src, saved)
                    dst = os.path.join(profiles_copy, rel)
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    shutil.copyfile(src, dst)
            return root, profiles_copy

        rroot, rprofiles = fresh_reload_profiles("oracle")
        out2 = os.path.join(run_dir, "out2")
        os.makedirs(out2)
        env2 = dict(os.environ, XDG_DATA_HOME=rroot)
        rc, _, err = run([oracle, "profile", rroot, name, out2], env=env2)
        if rc != 0:
            print(f"FAIL oracle reload rc={rc}")
            return False
        reloaded_oracle = read_bytes(os.path.join(out2, "oracle.txt"))
        b2 = os.path.join(run_dir, "blood-reload")
        os.makedirs(b2)
        _brroot, brprofiles = fresh_reload_profiles("blood")
        rnow = awards_value(reloaded_oracle)
        rc, _, err = run([blood_bin, "dump", brprofiles, name, b2, rnow])
        if rc != 0:
            print(f"FAIL blood reload rc={rc}")
            return False
        reloaded_blood = read_bytes(os.path.join(b2, "blood.txt"))
        ok &= compare_bytes(f"{name}: Blood reload", reloaded_oracle, reloaded_blood)
        ok &= check_login_increment(f"{name}: login increment", oracle_txt, reloaded_oracle, named)
        ok &= check_login_increment(f"{name}: Blood login increment", oracle_txt, reloaded_blood, named)
        # Second-generation files must match between readers and must not lose fields that
        # survived the first save; clock and login increment are expected to move.
        for rel in files:
            first_o = saved_bytes(os.path.join(profiles, rel))
            first_b = saved_bytes(os.path.join(bout, "saved", rel))
            second_o = saved_bytes(os.path.join(rprofiles, rel))
            second_b = saved_bytes(os.path.join(b2, "saved", rel))
            ok &= compare_bytes(f"{name}: second saved {rel}", second_o, second_b)
            ok &= compare_bytes(f"{name}: oracle stable {rel}",
                                normalized_generation(first_o), normalized_generation(second_o))
            ok &= compare_bytes(f"{name}: Blood stable {rel}",
                                normalized_generation(first_b), normalized_generation(second_b))
        return ok
    finally:
        shutil.rmtree(run_dir, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--oracle", required=True)
    ap.add_argument("--blood-bin", required=True)
    ap.add_argument("--profiles", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--name", action="append", default=[])
    ap.add_argument("--controls", action="append", default=[])
    ap.add_argument("--inventory", action="append", default=[])
    ap.add_argument("--maplist", action="append", default=[])
    args = ap.parse_args()
    os.makedirs(args.work, exist_ok=True)
    names = args.name or ["0001", "Default"]
    all_ok = True
    for name in names:
        check_name(name)
        print(f"== profile {name} ==")
        all_ok &= compare_profiles(name, args.profiles, args.work, args.oracle, args.blood_bin)
    for path in args.controls:
        print(f"== controls {path} ==")
        if not os.path.isfile(path):
            print(f"FAIL controls input missing: {path}")
            all_ok = False
            continue
        cdir = tempfile.mkdtemp(prefix="controls-", dir=args.work)
        try:
            oout = os.path.join(cdir, "oracle-controls.txt")
            bout = os.path.join(cdir, "blood-controls.txt")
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
            all_ok &= compare_bytes(os.path.basename(path), read_bytes(oout), read_bytes(bout))
        finally:
            shutil.rmtree(cdir, ignore_errors=True)
    inv_rows = {}
    for root in args.inventory:
        print(f"== inventory {root} ==")
        inv_ok, rows = check_inventory(root, args.work, args.oracle, args.blood_bin)
        all_ok &= inv_ok
        inv_rows[os.path.abspath(root)] = rows
    for spec in args.maplist:
        if "|" not in spec:
            print(f"FAIL maplist spec needs ROOT|MOD: {spec}")
            all_ok = False
            continue
        root, mod_path = spec.split("|", 1)
        print(f"== maplist {root} {mod_path} ==")
        rows = inv_rows.get(os.path.abspath(root))
        if rows is None:
            inv_ok, rows = check_inventory(root, args.work, args.oracle, args.blood_bin)
            all_ok &= inv_ok
            inv_rows[os.path.abspath(root)] = rows
        if rows is None:
            all_ok = False
            continue
        all_ok &= check_maplist(root, mod_path, rows, args.work, args.oracle, args.blood_bin)
    print("PASS" if all_ok else "FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
