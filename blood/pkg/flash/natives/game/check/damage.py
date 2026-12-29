#!/usr/bin/env python3
"""Break one real line in a scratch copy of each function and confirm the comparison catches it.

Every offered game native and every public list row builder gets one source-line mutation in a
temporary copy of the package. The mutated file must still compile and the F3 comparison test
must actually produce output; missing output, a failed compile or a trap is not counted as a
catch. The expected output comes from the C++ oracle run on the same seeded random case groups.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
GAME = HERE.parent
BLOOD_ROOT = GAME.parents[3]
BLOOD_BIN = os.environ.get("BLOOD", "blood")
ORACLE = os.environ.get("ORACLE")
sys.path.insert(0, str(HERE))
import compare as cmp_mod  # noqa: E402
import gen_cases  # noqa: E402


def function_span(text, name):
    m = re.search(r"^(?:pub )?fn " + re.escape(name) + r"\b", text, re.M)
    if not m:
        return None
    brace = text.find("{", m.end())
    if brace < 0:
        return None
    start_body = brace + 1
    depth = 1
    i = start_body
    while i < len(text):
        c = text[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return start_body, i
        i += 1
    return None


def candidate_mutations(src, span):
    a, b = span
    body = src[a:b]
    out = []
    seen = set()

    def add(rel_start, rel_end, repl, desc):
        new_body = body[:rel_start] + repl + body[rel_end:]
        mutated = src[:a] + new_body + src[b:]
        if mutated == src or mutated in seen:
            return
        seen.add(mutated)
        out.append((desc, mutated))

    offset = 0
    for line in body.splitlines(keepends=True):
        stripped = line.strip()
        if not stripped or stripped.startswith("//"):
            offset += len(line)
            continue
        code = line
        cut = code.find("//")
        if cut >= 0:
            code = code[:cut]
        # String literal contents (leave quotes in place), skipping comments.
        for m in re.finditer(r'"([^"\\$]*)"', code):
            add(offset + m.start(1), offset + m.end(1), "BROKEN", "string literal line %d" % (body[:offset].count("\n") + 1))
            if len(out) >= 3:
                break
        if len(out) >= 3:
            break
        offset += len(line)

    offset = 0
    for line in body.splitlines(keepends=True):
        stripped = line.strip()
        if not stripped or stripped.startswith("//"):
            offset += len(line)
            continue
        code = line
        cut = code.find("//")
        if cut >= 0:
            code = code[:cut]
        m = re.search(r"\b(true|false)\b", code)
        if m:
            repl = "false" if m.group(1) == "true" else "true"
            add(offset + m.start(), offset + m.end(), repl, "boolean line %d" % (body[:offset].count("\n") + 1))
        m = re.search(r"==|!=|<=|>=|<|>", code)
        if m:
            swap = {"==": "!=", "!=": "==", "<=": ">", ">=": "<", "<": ">", ">": "<"}
            add(offset + m.start(), offset + m.end(), swap[m.group(0)], "operator line %d" % (body[:offset].count("\n") + 1))
        m = re.search(r"(?<![A-Za-z0-9_])(-?[0-9]+(?:\.[0-9]+)?)", code)
        if m:
            text = m.group(1)
            try:
                repl = str(int(text) + 1) if "." not in text else repr(float(text) + 1.0)
            except ValueError:
                repl = "9"
            add(offset + m.start(), offset + m.end(), repl, "number line %d" % (body[:offset].count("\n") + 1))
        offset += len(line)
        if len(out) >= 24:
            break
    if not out:
        offset = 0
        for line in body.splitlines(keepends=True):
            if line.strip() and not line.strip().startswith("//"):
                add(offset, offset + len(line), "\n", "removed delegated line 1")
                break
            offset += len(line)
    return out


def split_lines(text):
    return [cmp_mod.normalize(x) for x in text.splitlines()]


DEPENDENT_PROBES = {
    "profile_set_selected_equipment": [
        "call dice.General.getListEntries t:wpstats~0 w:0 w:20",
    ],
    "profile_set_selected_unlock_equipment": [
        "call dice.General.getListEntries t:wpunlockstats~0 w:0 w:20",
    ],
    "playerstats_select_unlock": [
        "call dice.General.getListEntries t:wpstats~0 w:0 w:20",
        "call dice.General.getListEntries t:wpuunlockstats~0 w:0 w:20",
        "call dice.General.getListEntries t:uweapons w:0 w:20",
    ],
    "controlsettings_set_active_control_map": [
        line
        for i in range(7)
        for line in (
            "call dice.bf2.ControlSettings.setActiveControlMap w:%d" % i,
            "call dice.bf2.ControlSettings.getMappedString w:0 f:0 f:0",
        )
    ],
}

EMPTY_NOOPS = {"audiosettings_set_number_of_voices", "audiosettings_set_sound_detail"}

STATE_TESTS = {
    "general_set_equipment_index": "General.setEquipmentIndex stores",
}


def main():
    if not ORACLE or not os.path.exists(ORACLE):
        print("set ORACLE to the built C++ oracle executable", file=sys.stderr)
        return 2
    handler_src = (GAME / "handlers.blood").read_text()
    list_src = (GAME / "lists.blood").read_text()
    offers = re.findall(r'offer\(mut m, "([^"]+)", "([^"]+)", ([a-z0-9_]+)\)', handler_src)
    base_lines = [l.strip() for l in (HERE / "cases.script").read_text().splitlines() if l.strip() and not l.strip().startswith("#")]
    lines, groups = gen_cases.generate(base_lines, 20271229, 100)
    group_by_line = {line: idx for idx, line, _, _ in groups}
    group_ranges = {idx: (start, end) for idx, _, start, end in groups}

    list_tokens = {
        "list_player_stats": ["playerStats"],
        "list_weapon_stats": ["wpstats", "wpunlockstats", "wpuunlockstats"],
        "list_profile_selection": ["profileSelection"],
        "list_unlock_equipment": ["unlockeq"],
        "list_unlock_weapons": ["uweapons"],
        "list_current_unlock_stats": ["custats"],
        "list_date_of_birth": ["dateOfBirth"],
    }
    list_src_orig = list_src
    targets = []
    for path, name, fn in offers:
        line = "call dice.%s.%s" % (path, name)
        match = next((b for b in base_lines if b == line or b.startswith(line + " ")), None)
        if match is None:
            print("NO CASE for %s.%s" % (path, name), file=sys.stderr)
            return 2
        targets.append(("handler", fn, "handlers.blood", [group_by_line[match]]))
    for fn, tokens in list_tokens.items():
        idxs = []
        for b in base_lines:
            if not b.startswith("call dice.General.getListEntries "):
                continue
            tok = b.split()[2][2:].split("~")[0]
            if tok in tokens:
                idxs.append(group_by_line[b])
        if not idxs:
            print("NO CASE for list function", fn, file=sys.stderr)
            return 2
        targets.append(("list", fn, "lists.blood", idxs))

    work = Path(tempfile.mkdtemp(prefix="f3-damage-"))
    work_blood = work / "blood"
    shutil.copytree(BLOOD_ROOT, work_blood)
    caught = 0
    missed = []
    try:
        for n, (kind, fn, rel, idxs) in enumerate(targets, 1):
            subset = []
            for idx in sorted(idxs):
                start, end = group_ranges[idx]
                subset.extend(lines[start:end])
            subset.extend(DEPENDENT_PROBES.get(fn, []))
            subset_path = work / "subset.script"
            subset_path.write_text("\n".join(subset) + "\n")
            exp = subprocess.run([ORACLE, str(subset_path)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            if exp.returncode != 0:
                print("ORACLE-FAIL %s rc=%d" % (fn, exp.returncode), flush=True)
                missed.append(fn)
                continue
            expected = split_lines(exp.stdout)
            src = handler_src if kind == "handler" else list_src_orig
            span = function_span(src, fn)
            if span is None:
                print("MISSED-NOSPACE %s" % fn, flush=True)
                missed.append(fn)
                continue
            dest = work_blood / "pkg/flash/natives/game" / rel
            original = dest.read_text()
            caught_here = False
            tried = 0
            invalid = 0
            candidates = candidate_mutations(src, span)
            if not candidates and fn in EMPTY_NOOPS:
                mutated = src.replace(", %s)" % fn, ", audiosettings_set_voip_enabled)", 1)
                if mutated != src:
                    candidates = [("offer registration", mutated)]
            for desc, mutated in candidates:
                tried += 1
                dest.write_text(mutated)
                out_path = work / "one.out"
                if out_path.exists():
                    out_path.unlink()
                env = dict(os.environ)
                env["F3_SCRIPT"] = str(subset_path)
                env["F3_OUT"] = str(out_path)
                p = subprocess.run([BLOOD_BIN, "test", "pkg/flash", "-k", "F3 natives"],
                                   cwd=str(work_blood), env=env, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True)
                if p.returncode != 0 or not out_path.exists():
                    invalid += 1
                    continue
                got = split_lines(out_path.read_text())
                if got != expected:
                    caught += 1
                    caught_here = True
                    print("CAUGHT %s (%d/%d) via %s" % (fn, n, len(targets), desc), flush=True)
                    break
                if fn in STATE_TESTS:
                    q = subprocess.run([BLOOD_BIN, "test", "pkg/flash", "-k", STATE_TESTS[fn]],
                                       cwd=str(work_blood), env=env, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, text=True)
                    if q.returncode != 0:
                        caught += 1
                        caught_here = True
                        print("CAUGHT %s (%d/%d) via %s + %s" % (fn, n, len(targets), desc, STATE_TESTS[fn]), flush=True)
                        break
            dest.write_text(original)
            if not caught_here:
                missed.append(fn)
                print("MISSED %s tried=%d invalid=%d" % (fn, tried, invalid), flush=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("damaged %d functions: caught %d, missed %d" % (len(targets), caught, len(missed)), flush=True)
    if missed:
        print("missed: " + ", ".join(missed), flush=True)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
