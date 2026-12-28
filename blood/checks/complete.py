#!/usr/bin/env python3
"""The client completeness check of plan-client.md section 5, in one table.

    blood/checks/complete.py [--recordings DIR] [--pictures DIR] [--client-list FILE] [--work DIR]

Every row says same, different, not built or not checked:
  Files         every client file of client_sizes.py is followed in Blood or on the exception list
  Replay        both recorded sessions into Blood hold the C++ client's values on every tick
  Sent          both clients send the same bytes for the same actions
  Values drawn  the drawn list at 40 chosen frames is the same
  Pictures      20 places and 20 moments differ no more than two C++ pictures of the same view
  Hands         one script presses every key and opens every menu, display and map page in both clients
  Live          30 minutes on Gaza and Gulf_of_Oman on the unchanged C++ server without the bridge
  Broken copy   one Blood line broken per row makes that row say different

A row whose recording, reference pictures or Blood code is absent never says same: a missing recording
says not checked, and a missing Blood side says not built. The command prints `complete` and exits 0
only when every row says same. It changes no game code.
"""
import argparse
import dataclasses
import pathlib
import re
import shutil
import sys
import tempfile

sys.dont_write_bytecode = True
CHECKS = pathlib.Path(__file__).resolve().parent
if str(CHECKS) not in sys.path:
    sys.path.insert(0, str(CHECKS))

import complete_files  # noqa: E402
import complete_pictures  # noqa: E402
import complete_record  # noqa: E402

REPO = CHECKS.parents[1]
ROWS = ("Files", "Replay", "Sent", "Values drawn", "Pictures", "Hands", "Live", "Broken copy")


@dataclasses.dataclass
class Row:
    name: str
    cases: int = None
    differences: int = None
    damaged: str = "-"
    result: str = "not built"
    note: str = ""


@dataclasses.dataclass
class Ctx:
    work: pathlib.Path
    recordings: pathlib.Path
    pictures: pathlib.Path
    blood_root: pathlib.Path
    checks_dir: pathlib.Path
    client_list: pathlib.Path = None
    damage: bool = True


def format_cases(value):
    return "-" if value is None else f"{value:,}"


def table(rows):
    head = ["row", "cases", "differences", "damaged copy", "result"]
    body = [[row.name, format_cases(row.cases), format_cases(row.differences), row.damaged, row.result]
            for row in rows]
    widths = [max(len(r[i]) for r in [head] + body) for i in range(len(head))]
    lines = ["| " + " | ".join(c.ljust(w) for c, w in zip(head, widths)) + " |",
             "|" + "|".join("-" * (w + 2) for w in widths) + "|"]
    lines += ["| " + " | ".join(c.ljust(w) for c, w in zip(r, widths)) + " |" for r in body]
    return "\n".join(lines)


def files_row(ctx):
    info = complete_files.evaluate(ctx.checks_dir, ctx.blood_root, ctx.client_list)
    row = Row("Files", cases=info["cases"], differences=info["differences"],
              result="same" if info["differences"] == 0 else "different", note=info["note"])
    if not ctx.damage:
        row.damaged = "-"
        return row
    row.damaged = files_damage(ctx, info["differences"])
    return row


def files_damage(ctx, clean_differences):
    target, old, new = complete_files.DAMAGE
    scratch = ctx.work / "files-damage"
    shutil.rmtree(scratch, ignore_errors=True)
    try:
        shutil.copytree(ctx.blood_root, scratch)
        file = scratch / target
        text = file.read_text(encoding="utf-8")
        count = text.count(old)
        if count != 1:
            return f"MISSED (the damage line occurs {count} times in {target})"
        file.write_text(text.replace(old, new), encoding="utf-8")
        broken = complete_files.evaluate(ctx.checks_dir, scratch, ctx.client_list)
        delta = broken["differences"] - clean_differences
        if delta > 0:
            return f"caught ({delta})"
        return "MISSED"
    except Exception as error:  # a missing file or unreadable line is a failed proof, not a pass
        return f"MISSED ({type(error).__name__}: {error})"


def find_sessions(folder):
    """The two recorded C++ sessions, or (None, why they cannot be named)."""
    folder = pathlib.Path(folder)
    if not folder.is_dir():
        return None, f"needs the two recorded sessions of the C++ client; no folder at {folder}"
    files = sorted(p for p in folder.iterdir()
                   if p.is_file() and p.suffix == ".record" and not p.name.startswith("blood-"))
    if not files:
        return None, f"needs the two recorded sessions of the C++ client; no *.record files under {folder}"

    def find(pattern):
        return next((p for p in files if re.search(pattern, p.name, re.IGNORECASE)), None)

    gaza, oman = find(r"gaza|on.?foot"), find(r"oman|gulf|vehicle")
    if gaza and oman and gaza != oman:
        return [("gaza_2", gaza), ("Gulf_of_Oman", oman)], ""
    if len(files) == 2:
        return [("session one", files[0]), ("session two", files[1])], ""
    if len(files) < 2:
        return None, f"needs the two recorded sessions of the C++ client; found {len(files)} under {folder}"
    return None, (f"needs the two recorded sessions of the C++ client (gaza_2 on foot and Gulf_of_Oman with "
                  f"vehicles); {len(files)} *.record files under {folder} and none can be told apart")


def blood_counterpart(folder, cpp):
    folder = pathlib.Path(folder)
    for candidate in (folder / f"blood-{cpp.name}", folder / "blood" / cpp.name):
        if candidate.is_file():
            return candidate
    return None


def session_inputs(ctx):
    sessions, why = find_sessions(ctx.recordings)
    if sessions is None:
        return None, None, why
    blood = {}
    missing = [label for label, path in sessions if blood_counterpart(ctx.recordings, path) is None]
    if missing:
        return sessions, None, (f"C++ recordings are present ({', '.join(p.name for _, p in sessions)}); "
                                f"no Blood replay recording for {', '.join(missing)} "
                                f"(the Blood replay program is not built)")
    for label, path in sessions:
        blood[label] = blood_counterpart(ctx.recordings, path)
    return sessions, blood, ""


def sample_note(comp):
    if comp.count == 0:
        return "0 differences"
    tick, field, value, other = comp.samples[0]
    shown = f"{value!r}"[:60]
    shown_other = f"{other!r}"[:60]
    more = " (more not shown)" if comp.truncated else ""
    return f"{comp.count} differences{more}; first at tick {tick}, {field}: {shown} != {shown_other}"


def replay_row(ctx):
    sessions, blood, why = session_inputs(ctx)
    if sessions is None:
        return Row("Replay", damaged="not checked", result="not checked", note=why)
    if blood is None:
        return Row("Replay", damaged="not built", result="not built", note=why)
    total = cases = 0
    details = []
    for label, cpp in sessions:
        comp = complete_record.replay_differences(cpp, blood[label])
        total += comp.count
        cases += comp.cases
        details.append(f"{label}: {comp.cases} ticks, {sample_note(comp)}")
    note = "; ".join(details)
    return Row("Replay", cases=cases, differences=total, damaged="not built",
               result="same" if total == 0 else "different", note=note)


def sent_row(ctx):
    sessions, blood, why = session_inputs(ctx)
    if sessions is None:
        return Row("Sent", damaged="not checked", result="not checked", note=why)
    if blood is None:
        return Row("Sent", damaged="not built", result="not built", note=why)
    total = cases = 0
    details = []
    for label, cpp in sessions:
        comp = complete_record.sent_differences(cpp, blood[label])
        total += comp.count
        cases += comp.cases
        details.append(f"{label}: {comp.cases} ticks, {sample_note(comp)}")
    note = "; ".join(details)
    return Row("Sent", cases=cases, differences=total, damaged="not built",
               result="same" if total == 0 else "different", note=note)


def drawn_row(ctx):
    sessions, blood, why = session_inputs(ctx)
    if sessions is None:
        return Row("Values drawn", damaged="not checked", result="not checked", note=why)
    if blood is None:
        return Row("Values drawn", damaged="not built", result="not built", note=why)
    total = cases = listed_total = 0
    details = []
    for label, cpp in sessions:
        comp, listed_cpp, listed_blood = complete_record.drawn_differences(cpp, blood[label])
        total += comp.count
        cases += comp.cases
        listed_total += listed_cpp
        if listed_cpp != listed_blood:
            total += 1
        details.append(f"{label}: {listed_cpp} listed frames, {sample_note(comp)}")
    if listed_total < 40:
        total += 1
        details.append(f"only {listed_total} listed frames across both sessions; 40 are required")
    note = "; ".join(details)
    return Row("Values drawn", cases=listed_total, differences=total, damaged="not built",
               result="same" if total == 0 else "different", note=note)


def pictures_row(ctx):
    info = complete_pictures.evaluate(ctx.pictures)
    damaged = "not checked" if info["result"] == "not checked" else "not built"
    return Row("Pictures", cases=info["cases"], differences=info["differences"], damaged=damaged,
               result=info["result"], note=info["note"])


def hands_row(ctx):
    return Row("Hands", damaged="not built", result="not built",
               note="needs one script that presses every key binding and opens every menu, display and map page "
                    "in both clients; Blood has no menus, display pages or map pages yet")


def live_row(ctx):
    return Row("Live", damaged="not built", result="not built",
               note="needs the unchanged C++ server without the bridge: 30 minutes on Gaza and Gulf_of_Oman, ten "
                    "joins, leaves and reconnects, one map change and one recording played; Blood still talks "
                    "through the bridge (the game's own network code is not built)")


def broken_row(rows, damage_enabled):
    caught = [row.name for row in rows if row.damaged.startswith("caught")]
    missed = [row.name for row in rows if row.damaged.startswith("MISSED")]
    pending = [row.name for row in rows if row.name not in caught and row.name not in missed]
    if not damage_enabled:
        return Row("Broken copy", damaged="-", result="not built", note="damage tests skipped (--no-damage)")
    if missed:
        return Row("Broken copy", cases=len(caught), differences=len(missed), damaged="-", result="different",
                   note=f"a broken Blood line went unnoticed in: {', '.join(missed)}")
    if len(caught) == len(rows):
        return Row("Broken copy", cases=len(rows), differences=0, damaged="-", result="same",
                   note=f"every row caught its broken Blood line: {', '.join(caught)}")
    return Row("Broken copy", cases=len(caught), differences=None, damaged="-", result="not built",
               note=f"caught: {', '.join(caught) or 'none'}; wait for their Blood code or recordings: "
                    f"{', '.join(pending)}")


def run(ctx):
    rows = [files_row(ctx), replay_row(ctx), sent_row(ctx), drawn_row(ctx), pictures_row(ctx),
            hands_row(ctx), live_row(ctx)]
    rows.append(broken_row(rows, ctx.damage))
    return rows


def main():
    home = pathlib.Path.home()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    default_recordings = pathlib.Path(home / "Games/openbf2-blood/recordings")
    parser.add_argument("--recordings", default=str(default_recordings),
                        help="folder holding the C++ recordings; Blood recordings sit beside them as blood-*.record")
    parser.add_argument("--pictures", help="folder holding views.tsv and the C++/Blood pictures; default <recordings>/pictures")
    parser.add_argument("--client-list", help="client-files.txt from client_sizes.py, to check complete-files.tsv against")
    parser.add_argument("--blood-root", default=str(REPO / "blood"), help="Blood tree the Files row checks")
    parser.add_argument("--work", help="scratch folder outside the repository; default: a new temporary folder")
    parser.add_argument("--no-damage", action="store_true", help="skip the Broken copy row's scratch copies")
    args = parser.parse_args()
    keep = args.work is not None
    work = pathlib.Path(args.work or tempfile.mkdtemp(prefix="complete-")).resolve()
    if work.is_relative_to(REPO):
        sys.exit("complete: the work folder holds scratch copies; keep it outside the repository")
    work.mkdir(parents=True, exist_ok=True)
    recordings = pathlib.Path(args.recordings).resolve()
    ctx = Ctx(work=work, recordings=recordings, pictures=pathlib.Path(args.pictures).resolve() if args.pictures
              else recordings / "pictures", blood_root=pathlib.Path(args.blood_root).resolve(),
              checks_dir=CHECKS, client_list=pathlib.Path(args.client_list).resolve() if args.client_list else None,
              damage=not args.no_damage)
    rows = run(ctx)
    out = table(rows) + "\n\nnotes:\n" + "\n".join(f"  {row.name}: {row.note}" for row in rows) + "\n"
    not_same = [row for row in rows if row.result != "same"]
    out += ("\ncomplete\n" if not not_same else
            f"\nnot complete: {len(not_same)} of {len(rows)} rows are not same\n")
    print(out)
    if not keep:
        shutil.rmtree(work, ignore_errors=True)
    return 0 if not not_same else 1


if __name__ == "__main__":
    sys.exit(main())
