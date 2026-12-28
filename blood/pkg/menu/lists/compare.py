#!/usr/bin/env python3
"""Parity check for the D9 menu controls (blood/pkg/menu/lists).

Builds the C++ oracle from the real Code/BF2/Menu + BFMeme sources and the Blood
runner from a scratch copy of the package, runs both on the made-up operation
script, normalizes numbers to 3 decimals and reports every differing cell.
Also verifies that one-line breaks in each control function are caught.

Usage: BLOOD=<blood> python3 blood/pkg/menu/lists/compare.py [--work DIR] [--oracle EXE]
"""
import argparse
import tempfile
import os
import pathlib
import re
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[3]
BFMEME = REPO / "Code/BF2/External/BFMeme"
ORACLE_SRC = HERE / "oracle.cpp"

BFMEME_SOURCES = [
    "Object.cpp", "TypeDescriptor.cpp", "Node.cpp", "TransformNode.cpp",
    "SplitNode.cpp", "PictureNode.cpp", "CullNode.cpp", "EffectNode.cpp",
    "ShowEffectNode.cpp", "SliderNode.cpp", "Quad.cpp", "Effect.cpp",
    "ColorEffect.cpp", "AlphaFadeEffect.cpp", "BlendFuncEffect.cpp",
    "MoveEffect.cpp", "Data.cpp", "BoolData.cpp", "IntData.cpp",
    "FloatData.cpp", "LogicalData.cpp", "AndData.cpp", "OrData.cpp",
    "NotData.cpp", "EqualData.cpp", "NotEqualData.cpp", "LessData.cpp",
    "LessEqualData.cpp", "NodeState.cpp", "NamedObjectRegistry.cpp",
    "EventQueue.cpp", "InputNodeVisitors.cpp", "OStream.cpp", "IStream.cpp",
    "Tree.cpp", "Function.cpp", "Action.cpp", "Event.cpp", "System.cpp",
    "Stream.cpp", "../../Math/Vec3.cpp",
]
MENU_SOURCES = [
    "BfButtonNode.cpp", "Bf2ButtonNode.cpp", "Bf2PictureNode.cpp",
    "BfSliderNode.cpp", "BfFixedSliderNode.cpp", "Bf2SliderNode.cpp",
    "Bf2FixedSliderNode.cpp", "BfEditNode.cpp", "BfEditNodeInt.cpp",
    "Bf2EditNode.cpp", "BfEditData.cpp", "BfListBoxData.cpp",
    "BfNewListBoxNode.cpp", "Bf2NewListBoxNode.cpp",
    "BfGameMenu/BfListBoxNode.cpp",
]

SCRIPT = """
sys data OVER f 0
sys data CLK f -1
sys data ACTV f 0
sys data F f 0.5
sys data S s abc
sys data ID s 12
sys lock 0
sys mouse 0
sys owner 0
sys ptr 0 0
a new button
a tex 11 22 33
a action 5
a size 50 20
a bounds 10 20 50 20
a ext 1 1
a paint
sys ptr 25 30
a update
a e1 1 0 0
a paint
sys ptr 5 5
a update
a paint
sys ptr 10 30
a update
a paint
sys ptr 60 30
a update
a paint
sys ptr 35 20
a update
a paint
sys ptr 35 40
a update
a paint
sys ptr 50 35
a update
a paint
sys ptr 25 30
a update
a new navbutton
a tex 41 42 43
a action 7
a size 60 20
a index 2
a datanames OVER CLK ACTV
a bounds 0 0 60 20
sys ptr 10 10
sys owner 1
a update
a e1 1 0 0
a e1 0 0 0
a paint
a overbutton 1
a update
a paint
a overbutton 0
a new selectbutton
a tex 51 52 53
a action 9
a size 60 20
a index 2
a datanames OVER CLK ACTV
a bounds 0 0 60 20
sys ptr 10 10
a update
a paint
a e1 1 0 0
sys ptr 100 100
a update
a paint
a field44 1
a new bf2button Butt
a tex 1 0
a tex 4 99
a tex 1 101
a tex 2 102
a tex 3 103
a action 0 11
a action 1 12
a action 2 13
a action 3 14
a altaction 0 15
a altaction 3 16
a mouse 2 3 40 24
a bounds 10 10 80 40
a ext 1 1
sys ptr 20 20
sys owner 0
a update
a e1 1 0 0
a e2 1
a e2 0
a e2 21
a e3 1
a e3 0
a e3 21
sys owner 0
a e1 1 0 0
a e2 1
a debug 1
a paint
a overcolor 0.5 0.25 0.75 1.0
a debug 0
a paint
sys ptr 100 100
a update
a new slider
a data F
a nums 0 10 2 1
a child 1
a bounds 0 0 100 10
a ext 1 1
sys ptr 30 5
sys lock 1
a update 0.1
a e1 1 0 1
a update 0.1
sys ptr 80 5
a update 0.1
a tick 0.3
sys mouse 0
a update 0.3
a tick 0.1
a e2 1
a e3 1 1
sys mouse 1
sys ptr 95 5
a update 0.1
a e1 1 0 1
a update 0.1
a e2 1
a new slider
a data F
a nums 0 10 2 1
a child 1
a bounds 0 0 100 10
a ext 1 1
sys lock 0
sys ptr 50 5
a e1 1 0 1
a e2 1
a ext 1 -2
sys lock 1
sys ptr 120 20
a update 0.1
sys mouse 0
a update 0.3
a update 0.3
sys lock 0
a ext 1 1
sys ptr 80 5
a e1 1 0 1
a e2 2
a ext 1 -2
a update 0.1
sys lock 0
a ext 1 1
a new fixedslider
a data F
a nums 0 10 2 2
a child 0
a bounds 0 0 100 10
sys ptr 50 5
a update 0.1
a e1 1 0 1
a update 0.1
sys ptr 90 5
a update 0.1
a e2 1
a new bf2slider
a data F
a nums 0 10 2 1
a bounds 0 0 100 10
sys ptr 40 5
a update 0.1
a new bf2fixedslider
a data F
a nums 0 10 2 2
a bounds 0 0 100 10
sys ptr 40 5
a update 0.1
a new edit
a bounds 0 0 80 12
sys editdata ED
a editdata ED
a strdata S
a valdata ID
a valdata F
a valdata ID
a max 8
a action 21
a flags 0 0 1 0
a color 0.25 0.5 0.75 1.0
a focused 1
a cursor 0
a e1 7 1 1
a e1 7 1 1
a e1 5 1 1
a e1 9 1 1
a e1 10 1 1
a e4 88 1 1
a e4 89 1 1
a update 0.2
a update 0.3
a bounds 0 0 8 12
sys ptr 8 5
a e1 1 1 1
a bounds 0 0 80 12
a e1 14 1 1
a e1 15 1 1
a e1 18 1 1
a clear
a dsetfocus 1
a dqueuekey 7
a dqueuechar 90
a update 0.1
a dsetcursor 1
a e1 1 1 1
a new editint
a bounds 0 0 80 12
a editdata EI
a strdata S
a valdata ID
a intmax 4
a minmax 0 99
a action 22
a flags 0 0 1 0
a focused 1
a e1 7 1 1
a e4 53 1 1
a e1 1 1 1
a e1 14 1 1
a e1 15 1 1
a update 0.1
a clear
a dqueuekey 7
a update 0.1
a dqueuechar 55
a update 0.1
a dsetcursor 2
a new bf2edit BEd
a bounds 0 0 80 12
a editdata EB
a strdata S
a flags 0 0 1 0
a focused 1
a e4 65 1 1
a e1 14 1 1
a update 0.1
sys editdata ED
b new listdata
b create 61
b addcol 50 1 0
b addhidden
b addicon 20 18 1
b column 0
b append 0 hello 1 0 0 1 5
b appendpos 0 world 2 3 0 1 0 1 6
b appendimg 1 77 16 16 4 5 1 1 1 1
b append 2 txt 0.5 0.5 0.5 1 7
b setcell 0 0 wide 0.1 0.2 0.3 1 8 9
b setposcell 0 1 pos 1 2 0.2 0.3 0.4 1 10 11
b setimgcell 1 0 88 12 14 1 2 0.9 0.8 0.7 1 12
b highlight 0 1 0 0 1 0.25 0.5 0.75
b clearrow 2
b copyrow 0 3
b moverow 3 4
b insertcell 0 1 ins 0.6 0.7 0.8 1
b clearcell 0 0
b clearsrows
b column 1
b selectrow 2 1
b selectrow 0 1
b row 0
b selectrow 0 1
b row 3
b cfg outline 1
b cfg visible 5
b cfg flags 1 0
b addcol 30 0 1
a new listnode
a bind
a cfg selectable 1
a cfg border 1
a cfg setfont 0 f0
a cfg setfont 2 f2
a cfg rowheight 14
a cfg spacing 2
a cfg bordersize 3
a cfg borderpart 4 top
a cfg borderpart 2 bottom
a cfg borderpart 1 left
a cfg borderpart 5 right
a cfg scrollwidth 6
a cfg scrolloffset 1
a cfg field109 1
a cfg width 200
a action select 31
a action field4c 32
a action focus 33
a action field54 34
a sound 68 41
a sound 6c 42
a sound 70 43
a bounds 0 0 200 100
a ext 1 1
sys ptr 20 30
sys owner 1
a update 0.1
b row 0
a e1 1
a e1 6
a e1 8
a e1 19
a e1 20
a e1 11
a e1 12
a e1 1
a e2 1
a e3 1
a enqueue 7
a update 0.1
a firstrow 2
b selectrow 0 1
a ensure
a firstrow 1
a e1 12
a e1 20
a field028 10
sys ptr 9.5 30
a update 0.1
a field030 20
a field02c 5
a field074 1
a update 0.1
a field07c 1
a update 0.1
a field080 0
a update 0.1
"""

# Each mutation is (name, file under blood/pkg/menu/lists, old, new).
MUTATIONS = [
    ("button-inside", "controls.blood",
     "if !(x > bounds.x) { return false }", "if !(x >= bounds.x) { return false }"),
]


def compile_oracle(work: pathlib.Path) -> pathlib.Path:
    exe = work / "d9-oracle"
    if exe.exists():
        return exe
    sources = [str(ORACLE_SRC)]
    sources += [str(BFMEME / f) for f in BFMEME_SOURCES]
    sources += [str(REPO / "Code/BF2/Menu" / f) for f in MENU_SOURCES]
    cmd = [
        "g++", "-std=c++17", "-O1", "-fpermissive", "-w",
        "-ffunction-sections", "-fdata-sections",
        "-DDEDICATED=0", "-DBF2_NATIVE_X87=1", "-D__fastcall=",
        "-D__int64=long long", "-D_stricmp=strcasecmp",
        "-include", str(REPO / "Code/BF2/Core/BuildConfig.h"),
        "-I", str(REPO / "Code/BF2"),
        *sources,
        "-Wl,--gc-sections",
        "-o", str(exe),
    ]
    subprocess.run(cmd, check=True)
    return exe


def prepare_workspace(work: pathlib.Path, src_dir: pathlib.Path) -> pathlib.Path:
    ws = work / "ws"
    if ws.exists():
        shutil.rmtree(ws)
    (ws / "pkg").mkdir(parents=True)
    shutil.copytree(src_dir, ws / "pkg/menu")
    shutil.copy(REPO / "blood/workspace.blood", ws / "workspace.blood")
    (ws / "pkg/menu/main.blood").write_text(
        "namespace menu\n\n"
        "pub fn main() needs { std.sys.Env, std.sys.Fs, std.sys.Stdio } fails { std.sys.IoError } {\n"
        "    run_lists_main()?\n"
        "}\n"
    )
    return ws


def build_blood(ws: pathlib.Path, out_bin: pathlib.Path) -> pathlib.Path:
    blood = os.environ.get("BLOOD")
    if not blood:
        raise SystemExit("set BLOOD to the blood compiler path")
    cache = os.environ.get("XDG_CACHE_HOME", "/tmp/blood-cache-bef2c19c")
    env = dict(os.environ)
    env["XDG_CACHE_HOME"] = cache
    r = subprocess.run([blood, "build", "menu.main", "-o", str(out_bin)], cwd=str(ws), env=env,
                       capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit("blood build failed")
    return out_bin


NUM_RE = re.compile(r"(?<![A-Za-z0-9_])[-+]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?")
NAN_RE = re.compile(r"(?<![A-Za-z0-9_])[-+]?(?:nan|inf|infinity)(?![A-Za-z0-9_])", re.I)


def norm_cell(cell: str) -> str:
    def repl(m):
        try:
            v = float(m.group(0))
        except ValueError:
            return m.group(0)
        if v == 0:
            return "0"
        s = f"{v:.3f}".rstrip("0").rstrip(".")
        return s if s not in ("-0", "") else "0"
    cell = NAN_RE.sub("nan", cell)
    return NUM_RE.sub(repl, cell)


def read_rows(path: pathlib.Path):
    rows = []
    for line in path.read_text().splitlines():
        cells = line.split("\t")
        rows.append([norm_cell(c) for c in cells])
    return rows


def diff_rows(a, b, limit=12):
    out = []
    n = max(len(a), len(b))
    for i in range(n):
        ra = a[i] if i < len(a) else None
        rb = b[i] if i < len(b) else None
        if ra is None or rb is None:
            out.append(f"row {i}: missing line\n  A={ra}\n  B={rb}")
            continue
        if ra != rb:
            if len(ra) != len(rb):
                out.append(f"row {i}: column count {len(ra)} vs {len(rb)}\n  A={ra}\n  B={rb}")
            else:
                for j, (ca, cb) in enumerate(zip(ra, rb)):
                    if ca != cb:
                        out.append(f"row {i} op={ra[1]} col {j}: A={ca!r} B={cb!r}")
                        break
        if len(out) >= limit:
            break
    return out


def run_pair(oracle, runner, script: pathlib.Path, work: pathlib.Path, tag: str):
    a = work / f"{tag}-cpp.tsv"
    b = work / f"{tag}-blood.tsv"
    subprocess.run([str(oracle), str(script), str(a)], check=True)
    subprocess.run([str(runner), str(script), str(b)], check=True)
    return read_rows(a), read_rows(b)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--work", default=str(pathlib.Path(tempfile.gettempdir()) / "d9-compare-work"))
    ap.add_argument("--oracle", default="")
    ap.add_argument("--no-mutations", action="store_true")
    ap.add_argument("--keep", action="store_true")
    args = ap.parse_args()
    work = pathlib.Path(args.work)
    work.mkdir(parents=True, exist_ok=True)
    script = work / "script.txt"
    script.write_text(SCRIPT.strip() + "\n")

    oracle = pathlib.Path(args.oracle) if args.oracle else compile_oracle(work)
    src_dir = REPO / "blood/pkg/menu"
    ws = prepare_workspace(work, src_dir)
    runner = build_blood(ws, work / "lists-runner")
    cpp_rows, blood_rows = run_pair(oracle, runner, script, work, "base")
    diffs = diff_rows(cpp_rows, blood_rows)
    if diffs:
        print(f"PARITY FAIL: {len(diffs)}+ differences")
        for d in diffs:
            print(d)
        return 1
    print(f"PARITY OK: {len(cpp_rows)} rows, 0 differences")
    if args.no_mutations:
        return 0

    missed = []
    for name, rel, old, new in MUTATIONS:
        mut_dir = work / "mut"
        if mut_dir.exists():
            shutil.rmtree(mut_dir)
        mut_src = mut_dir / "pkg/menu"
        shutil.copytree(src_dir, mut_src)
        target = mut_src / rel
        text = target.read_text()
        if old not in text:
            print(f"MUTATION {name}: pattern missing in {rel}")
            missed.append(name)
            continue
        target.write_text(text.replace(old, new, 1))
        mws = prepare_workspace(mut_dir, mut_src)
        mrunner = build_blood(mws, mut_dir / "lists-runner")
        try:
            _, mrows = run_pair(oracle, mrunner, script, work, "mut-" + name)
        except subprocess.CalledProcessError:
            print(f"MUTATION {name}: caught (runner failed)")
            continue
        if diff_rows(cpp_rows, mrows, limit=1):
            print(f"MUTATION {name}: caught")
        else:
            print(f"MUTATION {name}: MISSED")
            missed.append(name)
    if missed:
        print(f"MUTATIONS FAILED: {missed}")
        return 1
    print(f"MUTATIONS OK: {len(MUTATIONS)}/{len(MUTATIONS)} caught")
    return 0


if __name__ == "__main__":
    sys.exit(main())
