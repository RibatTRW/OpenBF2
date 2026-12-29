#!/usr/bin/env python3
"""Generate seeded random comparison calls for every F3 function and list branch.

Reads cases.script (one base call per function or list branch), writes 100 random argument sets
for each line, and cycles every function through ten host-state profiles so offline, no-disc,
failed-create, failed-select, no-unlock, favourite/history-off, mod and missing-map branches all
run.  Use --only GROUP to emit one base line's group for the damage check.
"""
import argparse
import random
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE / "cases.script"

STATE_KEYS = [
    ("disc", [1, 0]),
    ("online", [1, 0]),
    ("create", [1, 0]),
    ("select", [1, 0]),
    ("unlock", [1, 0]),
    ("fav", [1, 0]),
    ("hist", [1, 0]),
    ("mods", [0, 1, 2]),
    ("mod_at", [1, 0]),
]

# Ten profiles cover each flag's failure side, open and missing mods, and an all-off state.
PROFILES = [
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 2, "mod_at": 1},
    {"disc": 1, "online": 0, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 2, "mod_at": 1},
    {"disc": 0, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 2, "mod_at": 1},
    {"disc": 1, "online": 1, "create": 0, "select": 0, "unlock": 1, "fav": 1, "hist": 1, "mods": 2, "mod_at": 1},
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 0, "fav": 1, "hist": 1, "mods": 2, "mod_at": 1},
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 0, "hist": 0, "mods": 2, "mod_at": 1},
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 0, "mod_at": 0},
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 1, "mod_at": 1},
    {"disc": 1, "online": 1, "create": 1, "select": 1, "unlock": 1, "fav": 1, "hist": 1, "mods": 2, "mod_at": 0},
    {"disc": 0, "online": 0, "create": 0, "select": 0, "unlock": 0, "fav": 0, "hist": 0, "mods": 0, "mod_at": 0},
]

TEXT_POOL = [
    "bob", "ann", "bad", "fail", "weapon_a", "unlock_x", "Unlock~X", "Other~Y",
    "key", "filt", "prov", "high", "bf2tv", "help", "msg", "alpha", "beta",
    "_InfantryPlayerInputControlMap", "_defaultGameControlMap", "US", "MEC", "mods/bf2",
]
WORLD_POOL = [0, 1, 2, 3, 5, 7, 10, 12, 16, 23, 42, 64, 100, 140, 180, 255, 256, 404, -1]
NUM_POOL = [0.0, 1.0, 0.5, 0.25, 0.1, 0.75, 0.333333333, 2.0, 140.5, -2.25, 1e-4]


def rand_text(base, rng):
    value = rng.choice([base] + TEXT_POOL + ["w%03d" % rng.randrange(1000)])
    return value.replace(" ", "~")


def rand_whole(base, rng):
    if rng.random() < 0.25:
        return str(rng.randint(-5, 80))
    return str(rng.choice([base] + WORLD_POOL))


def rand_number(base, rng):
    if rng.random() < 0.25:
        value = rng.uniform(-10.0, 10.0)
    else:
        value = rng.choice([base] + NUM_POOL)
    text = repr(float(value))
    return text.replace(" ", "")


def rand_token(tok, path, rng):
    if tok.startswith("t:"):
        return "t:" + rand_text(tok[2:], rng)
    if tok.startswith("n:"):
        return "n:" + rand_number(float(tok[2:]), rng)
    if tok.startswith("w:"):
        if path == "dice.bf2.ControlSettings.setActiveControlMap":
            return "w:" + str(rng.randrange(0, 7))
        return "w:" + rand_whole(int(tok[2:]), rng)
    if tok.startswith("f:"):
        return "f:" + rng.choice(["0", "1"])
    return tok


def list_variant(token0, rng):
    parts = token0.split("~")
    name = parts[0]
    if name == "playerStats":
        which = rng.choice(list(range(0, 18)) + [18, -1])
        return f"playerStats~{which}", []
    if name in ("wpstats", "wpunlockstats", "wpuunlockstats"):
        if name == "wpstats":
            value = rng.choice(["weapon_a", "unlock_x", "unlock_x", ""])
            setup = [f"call dice.bf2.Profile.setSelectedEquipment t:{value}"]
        elif name == "wpunlockstats":
            value = rng.choice(["weapon_a", "unlock_x", "unlock_x", ""])
            setup = [f"call dice.bf2.Profile.setSelectedUnlockEquipment t:{value}"]
        else:
            if rng.random() < 0.4:
                setup = ["call dice.bf2.PlayerStats.selectFirstUnlock"]
            else:
                setup = [f"call dice.bf2.PlayerStats.selectUnlock t:{rng.choice(['Unlock~X', 'Other~Y', ''])}"]
        return name, setup
    if name == "profileSelection":
        return token0, []
    if name == "unlockeq":
        team = rng.choice([7, 3])
        kit = rng.choice([0, 1, 2, 0, 0])
        return f"unlockeq~{team}~{kit}", []
    if name == "dateOfBirth":
        return f"dateOfBirth~{rng.choice([0, 1, 2, 3])}", []
    if name in ("uweapons", "custats"):
        if rng.random() < 0.4:
            setup = ["call dice.bf2.PlayerStats.selectFirstUnlock"]
        else:
            setup = [f"call dice.bf2.PlayerStats.selectUnlock t:{rng.choice(['Unlock~X', 'Other~Y', ''])}"]
        return token0, setup
    raise SystemExit("unknown list token " + token0)


def state_lines(profile):
    return ["set %s %d" % (k, profile[k]) for k, _ in STATE_KEYS]


def generate(base_lines, seed, count=100, only=None):
    rng = random.Random(seed)
    out = []
    groups = []
    for idx, line in enumerate(base_lines):
        if only is not None and idx != only:
            continue
        toks = line.split()
        path = toks[1]
        out.append("# group %d %s" % (idx, line))
        group_start = len(out)
        is_list = path in ("dice.General.getListEntries", "General.getListEntries")
        per_profile = count // len(PROFILES)
        for pidx, profile in enumerate(PROFILES):
            out.extend(state_lines(profile))
            for n in range(per_profile):
                if is_list:
                    token0 = toks[2][2:] if len(toks) > 2 and toks[2].startswith("t:") else ""
                    new_token, setup = list_variant(token0, rng)
                    out.extend(setup)
                    start = rng.choice([0, 0, 1, 2, 5, 10, 20, 30])
                    cnt = rng.choice([-1, 0, 1, 2, 5, 10, 20, 31])
                    out.append(f"call {path} t:{new_token} w:{start} w:{cnt}")
                else:
                    args = [rand_token(t, path, rng) for t in toks[2:]]
                    suffix = (" " + " ".join(args)) if args else ""
                    out.append(f"call {path}{suffix}")
        if count % len(PROFILES) != 0:
            out.extend(state_lines(PROFILES[0]))
            for n in range(count % len(PROFILES)):
                if is_list:
                    token0 = toks[2][2:] if len(toks) > 2 and toks[2].startswith("t:") else ""
                    new_token, setup = list_variant(token0, rng)
                    out.extend(setup)
                    out.append(f"call {path} t:{new_token} w:{rng.choice([0, 1, 5])} w:{rng.choice([-1, 0, 1, 10])}")
                else:
                    args = [rand_token(t, path, rng) for t in toks[2:]]
                    suffix = (" " + " ".join(args)) if args else ""
                    out.append(f"call {path}{suffix}")
        groups.append((idx, line, group_start, len(out)))
    return out, groups


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=20271229)
    ap.add_argument("--count", type=int, default=100)
    ap.add_argument("--only", type=int, default=None)
    ap.add_argument("--base", default=str(BASE))
    ap.add_argument("--out", default="-")
    args = ap.parse_args()
    base_lines = [l.strip() for l in Path(args.base).read_text().splitlines() if l.strip() and not l.strip().startswith("#")]
    lines, _ = generate(base_lines, args.seed, args.count, args.only)
    text = "\n".join(lines) + "\n"
    if args.out == "-":
        sys.stdout.write(text)
    else:
        Path(args.out).write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
