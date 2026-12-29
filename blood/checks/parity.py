#!/usr/bin/env python3
"""Compares the Blood code with the C++ it follows, and prints one table.

    blood/checks/parity.py [--only PART,...] [--data GAME] [--work DIR] [--recordings DIR] [--live]

Every part runs twice: as it is, where it must show no difference, and with the part or its input
deliberately damaged, where it must show one. No difference is allowed except the one a part states,
measured from two C++ runs; this program never raises it. It exits 1 when any part differs, any damage
goes unnoticed, or any part could not run.
"""
import argparse
import importlib
import os
import pathlib
import shutil
import sys
import tempfile
import time

sys.dont_write_bytecode = True
import common  # noqa: E402
from live import record  # noqa: E402

PARTS = ["terrain", "archives", "scripts", "meshes", "soldiers", "walk", "bridge", "game", "pictures",
         "network", "hud", "sound", "window", "grass", "overgrowth", "objects",
         "ammunition"]


def speed(ns):
    if ns is None:
        return "-"
    for unit, size in (("s", 1e9), ("ms", 1e6), ("us", 1e3)):
        if ns >= size:
            return f"{ns / size:.3g} {unit}"
    return f"{ns:.3g} ns"


def table(rows):
    head = ["part", "check", "cases", "differences", "damaged copy", "C++ per case", "Blood per case", "result"]
    body = []
    for row, damage, result in rows:
        body.append([row.part, row.kind, f"{row.cases:,}" if row.cases else "-",
                     "-" if row.differences is None else f"{row.differences:,}", damage,
                     speed(row.cpp_ns), speed(row.blood_ns), result])
    widths = [max(len(r[i]) for r in [head] + body) for i in range(len(head))]
    lines = ["| " + " | ".join(c.ljust(w) for c, w in zip(head, widths)) + " |",
             "|" + "|".join("-" * (w + 2) for w in widths) + "|"]
    lines += ["| " + " | ".join(c.ljust(w) for c, w in zip(r, widths)) + " |" for r in body]
    return "\n".join(lines)


def judge(clean, broken):
    """What the damaged run proved, and the part's result."""
    if clean.baseline:
        return "-", "measured"
    if clean.differences is None:
        return "not run", "not run"
    if broken is None or broken.differences is None:
        damage = "not run"
    elif broken.differences > 0:
        damage = f"caught ({broken.differences:,})"
    else:
        damage = "MISSED"
    if clean.differences > 0:
        return damage, "DIFFERS"
    if damage == "MISSED" or damage == "not run":
        return damage, "UNPROVEN"
    return damage, "same"


def main():
    home = pathlib.Path.home()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", help="comma-separated parts: " + ", ".join(PARTS))
    parser.add_argument("--data", default=os.environ.get("BF2_BLOOD_DATA", str(home / "Games/openbf2-blood/game/pr-gaza2")))
    parser.add_argument("--work", help="a folder outside the repository; default: a new temporary one, removed at the end")
    parser.add_argument("--recordings", help="real inputs recorded from a running C++ game; default: <work>/recordings")
    parser.add_argument("--blood", default=os.environ.get("BLOOD") or shutil.which("blood"))
    parser.add_argument("--live", action="store_true", help="also run the C++ game: recordings, two-run baseline, pictures")
    args = parser.parse_args()
    if not args.blood:
        sys.exit("parity: no blood compiler; put it on PATH or set BLOOD")
    if not (pathlib.Path(args.data) / "mods/pr").is_dir():
        sys.exit(f"parity: no mods/pr under {args.data}; set --data or BF2_BLOOD_DATA")
    names = args.only.split(",") if args.only else PARTS
    unknown = [n for n in names if n not in PARTS]
    if unknown:
        sys.exit(f"parity: unknown part {unknown[0]}")
    keep = args.work is not None
    work = pathlib.Path(args.work or tempfile.mkdtemp(prefix="parity-")).resolve()
    if work.is_relative_to(common.REPO):
        sys.exit("parity: the work folder holds game files; keep it outside the repository")
    work.mkdir(parents=True, exist_ok=True)
    ctx = common.Ctx(work=work, data=pathlib.Path(args.data).resolve(), blood=str(pathlib.Path(args.blood).resolve()),
                     recordings=pathlib.Path(args.recordings).resolve() if args.recordings else work / "recordings",
                     live=args.live)
    rows, notes, failed = [], [], False
    if args.live and not (ctx.recordings / "cpp-spawn-2.png").exists() and {"terrain", "pictures"} & set(names):
        try:
            record.record(ctx)
        except common.Failed as error:
            notes.append(f"recording the C++ client failed: {error}")
            failed = True
    for name in names:
        started = time.monotonic()
        try:
            module = importlib.import_module(f"parts.{name}")
            clean = module.check(ctx, False)
            broken = module.check(ctx, True) if any(r.differences is not None and not r.baseline for r in clean) else []
        except common.Failed as error:
            clean, broken = [common.Row(name, "-", note=str(error))], []
            failed = True
        except Exception as error:  # a part's own fault is a row, so the other parts still report
            clean, broken = [common.Row(name, "-", note=f"{type(error).__name__}: {error}")], []
            failed = True
        for row in clean:
            twin = next((b for b in broken if (b.part, b.kind) == (row.part, row.kind)), None)
            damage, result = judge(row, twin)
            if result in ("DIFFERS", "UNPROVEN"):
                failed = True
            rows.append((row, damage, result))
            if row.note:
                notes.append(f"{row.part} ({row.kind}): {row.note}")
        print(f"{name}: {time.monotonic() - started:.0f} s", file=sys.stderr, flush=True)
    out = table(rows) + "\n\n" + "\n".join(notes) + "\n"
    print(out)
    (work / "parity.md").write_text(out)
    if not keep:
        shutil.rmtree(work, ignore_errors=True)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
