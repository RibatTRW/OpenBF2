#!/usr/bin/env python3
"""Compares blood/pkg/menu against the real C++ Code/BF2/External/BFMeme toolkit
across ALL Project Reality display scripts (menu_server.zip) and a made-up stress script,
then verifies broken-on-purpose mutations are caught.

Usage:
    BLOOD=<blood> python3 blood/pkg/menu/check/compare.py [--data <game>] [--work <dir>]
"""
import argparse
import math
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

REPO = pathlib.Path(__file__).resolve().parents[4]
BFMEME = REPO / "Code/BF2/External/BFMeme"
ORACLE_SRC = pathlib.Path(__file__).resolve().parent / "oracle.cpp"

BFMEME_SOURCES = [
    "Object.cpp",
    "TypeDescriptor.cpp",
    "Node.cpp",
    "TransformNode.cpp",
    "SplitNode.cpp",
    "PictureNode.cpp",
    "CullNode.cpp",
    "EffectNode.cpp",
    "ShowEffectNode.cpp",
    "SliderNode.cpp",
    "Quad.cpp",
    "Effect.cpp",
    "ColorEffect.cpp",
    "AlphaFadeEffect.cpp",
    "BlendFuncEffect.cpp",
    "MoveEffect.cpp",
    "Data.cpp",
    "BoolData.cpp",
    "IntData.cpp",
    "FloatData.cpp",
    "LogicalData.cpp",
    "AndData.cpp",
    "OrData.cpp",
    "NotData.cpp",
    "EqualData.cpp",
    "NotEqualData.cpp",
    "LessData.cpp",
    "LessEqualData.cpp",
    "NodeState.cpp",
    "NamedObjectRegistry.cpp",
    "EventQueue.cpp",
    "InputNodeVisitors.cpp",
    "OStream.cpp",
    "IStream.cpp",
    "Tree.cpp",
    "Function.cpp",
    "Action.cpp",
    "Event.cpp",
    "System.cpp",
    "Stream.cpp",
    "../../Math/Vec3.cpp",
]

MUTATIONS = [
    ("transform-position", "pkg/menu/types.blood",
     "x: parent.x + pos_x", "x: parent.x + pos_x + 1.0"),
    ("layer-order", "pkg/menu/builder.blood",
     "b.register_node(mut sys, parent, tr, txt, 1)",
     "b.register_node(mut sys, parent, tr, txt, 0)"),
    ("color-effect", "pkg/menu/effect.blood",
     "color_quad(mut quad, color)",
     "color_quad(mut quad, Color.white())"),
    ("blend-func", "pkg/menu/effect.blood",
     "quad.src_blend = src",
     "quad.src_blend = dst"),
    ("cull-fade", "pkg/menu/types.blood",
     "if unrounded > 1.0 { 1.0 } else { unrounded.to_f32() }",
     "if unrounded > 1.0 { 0.5 } else { unrounded.to_f32() }"),
]


def compile_oracle(work: pathlib.Path) -> pathlib.Path:
    exe = work / "cpp-oracle"
    if exe.exists():
        return exe
    sources = [str(ORACLE_SRC)] + [str(BFMEME / f) for f in BFMEME_SOURCES]
    cmd = [
        "g++", "-std=c++17", "-O2", "-fpermissive", "-w",
        "-ffunction-sections", "-fdata-sections",
        "-DDEDICATED=0", "-D__fastcall=", "-D__int64=long long", "-D_stricmp=strcasecmp",
        "-include", str(REPO / "Code/BF2/Core/BuildConfig.h"),
        "-I", str(REPO / "Code/BF2"),
        *sources,
        "-Wl,--gc-sections",
        "-o", str(exe),
    ]
    subprocess.run(cmd, check=True)
    return exe


def build_blood(blood_bin: str, workspace_dir: pathlib.Path, out_bin: pathlib.Path) -> pathlib.Path:
    subprocess.run([blood_bin, "build", "menu.main", "-o", str(out_bin)],
                   cwd=str(workspace_dir), check=True)
    return out_bin


def extract_all_pr_display_scripts(data_dir: pathlib.Path, out_path: pathlib.Path) -> int:
    """Flattens ALL Project Reality display scripts in mods/pr/content/menu_server.zip
    starting with hud/hudsetup/hudsetupmain.con (following `run` directives) and then
    including every remaining `.con` under `hud/hudsetup/` so 100% of PR display scripts run."""
    zp = data_dir / "mods/pr/content/menu_server.zip"
    if not zp.exists():
        raise FileNotFoundError(f"missing {zp}")

    with zipfile.ZipFile(zp) as zf:
        by_lower = {n.lower().replace("\\", "/"): n for n in zf.namelist()}
        visited = set()
        lines = []

        def load_script(rel_lower: str):
            rel_lower = rel_lower.lower().replace("\\", "/").lstrip("/")
            if rel_lower in visited:
                return
            if rel_lower not in by_lower:
                # Try relative to hud/hudsetup/
                alt = "hud/hudsetup/" + rel_lower
                if alt in by_lower:
                    rel_lower = alt
                else:
                    return
            visited.add(rel_lower)
            raw = zf.read(by_lower[rel_lower]).decode("latin-1", errors="replace")
            cur_dir = posix_dirname(rel_lower)
            in_rem = 0
            for raw_line in raw.splitlines():
                s = raw_line.strip()
                if not s:
                    continue
                low = s.lower()
                if low == "beginrem" or low.startswith("beginrem "):
                    in_rem += 1
                    continue
                if low == "endrem" or low.startswith("endrem "):
                    if in_rem > 0:
                        in_rem -= 1
                    continue
                if in_rem > 0 or low.startswith("rem ") or low == "rem":
                    continue
                if low.startswith("run "):
                    parts = s.split(None, 1)
                    if len(parts) == 2:
                        target = parts[1].strip().strip('"').replace("\\", "/")
                        if not target.lower().startswith("hud/"):
                            cand = (cur_dir + "/" + target) if cur_dir else target
                        else:
                            cand = target
                        load_script(cand)
                    continue
                lines.append(raw_line)

        load_script("hud/hudsetup/hudsetupmain.con")
        # Also run every remaining hudsetup script so all 336 PR display scripts are covered.
        for k in sorted(by_lower.keys()):
            if k.startswith("hud/hudsetup/") and k.endswith(".con") and k not in visited:
                load_script(k)

    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return len(visited)


def posix_dirname(p: str) -> str:
    idx = p.rfind("/")
    return p[:idx] if idx >= 0 else ""


def parse_tsv(path: pathlib.Path):
    rows = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line:
            continue
        cols = line.split("\t")
        rows.append(cols)
    return rows


def float_equal(a: str, b: str, tol: float = 1e-4) -> bool:
    if a == b:
        return True
    try:
        fa, fb = float(a), float(b)
        if math.isnan(fa) and math.isnan(fb):
            return True
        return abs(fa - fb) <= tol * max(1.0, abs(fa), abs(fb))
    except ValueError:
        return False


def compare_tsv(cpp_path: pathlib.Path, blood_path: pathlib.Path):
    c_rows = parse_tsv(cpp_path)
    b_rows = parse_tsv(blood_path)
    cases = max(len(c_rows), len(b_rows))
    diffs = 0
    first_diff = None
    for i in range(cases):
        if i >= len(c_rows) or i >= len(b_rows):
            diffs += 1
            if first_diff is None:
                first_diff = f"row {i}: length mismatch (cpp={len(c_rows)}, blood={len(b_rows)})"
            continue
        cr, br = c_rows[i], b_rows[i]
        if len(cr) != len(br):
            diffs += 1
            if first_diff is None:
                first_diff = f"row {i}: col count mismatch"
            continue
        # Cols 0..2 exact string (order, kind, name); cols 3..15 floats (place, size, z, quad, color); 16..17 int blend
        row_ok = (cr[0] == br[0] and cr[1] == br[1] and cr[2] == br[2]
                  and cr[16] == br[16] and cr[17] == br[17])
        if row_ok:
            for j in range(3, 16):
                if not float_equal(cr[j], br[j]):
                    row_ok = False
                    break
        if not row_ok:
            diffs += 1
            if first_diff is None:
                first_diff = f"row {i}: cpp={cr} vs blood={br}"
    return cases, diffs, first_diff


def run_pair(cpp_exe: pathlib.Path, blood_exe: pathlib.Path, script: pathlib.Path,
             work: pathlib.Path, tag: str, delta: str, all_vis: str):
    c_out = work / f"{tag}-cpp.tsv"
    b_out = work / f"{tag}-blood.tsv"
    t0 = time.monotonic()
    subprocess.run([str(cpp_exe), str(script), str(c_out), delta, all_vis], check=True)
    t_cpp = time.monotonic() - t0
    t0 = time.monotonic()
    subprocess.run([str(blood_exe), str(script), str(b_out), delta, all_vis], check=True)
    t_blood = time.monotonic() - t0
    cases, diffs, first_diff = compare_tsv(c_out, b_out)
    return cases, diffs, first_diff, t_cpp, t_blood


def make_stress_script(path: pathlib.Path):
    """Made-up display script exercising transforms, offsets, layers, colors, blends, fades, moves, lists, sliders."""
    path.write_text("""
hudItems.setBool ShowPanel 1
hudItems.setBool HidePanel 0
hudItems.setFloat ScoreVal 5
hudBuilder.createSplitNode IngameHud TestRoot
hudBuilder.createTransformNode TestRoot Panel 40 30 300 200
hudBuilder.setNodeOffset 5 -3
hudBuilder.createPictureNode Panel Bg 0 0 300 200
hudBuilder.setNodeColor 0.2 0.4 0.6 0.8
hudBuilder.addNodeBlendEffect 2 8
hudBuilder.createTextNode Panel Title 10 8 200 20
hudBuilder.setNodeColor 1.0 0.9 0.1 1.0
hudBuilder.createPictureNode Panel Icon 12 40 32 32
hudBuilder.setPictureNodeRotation 37
hudBuilder.setPictureNodeCenterPoint 16 16
hudBuilder.newLayer made_up_layer
hudBuilder.createPictureNode Panel Overlay 20 20 100 50
hudBuilder.setNodeShowVariable ShowPanel
hudBuilder.setNodeInTime 1.125
hudBuilder.addNodeAlphaShowEffect made_up_alpha
hudBuilder.addNodeMoveShowEffect 1.5708 20
hudBuilder.createPictureNode Panel ClampedFade 20 90 60 30
hudBuilder.setNodeShowVariable ShowPanel
hudBuilder.setNodeInTime 0.375
hudBuilder.addNodeAlphaShowEffect made_up_alpha
hudBuilder.createPictureNode Panel HiddenPic 0 0 10 10
hudBuilder.setNodeShowVariable HidePanel
hudBuilder.createPictureNode Panel LogicEq 100 100 40 40
hudBuilder.setNodeLogicShowVariable EQUAL ScoreVal 5
hudBuilder.createListNode Panel Roster 10 80 180 100 16 1
hudBuilder.createSliderNode Panel Volume 0.0 100.0 10.0 1.0
hudBuilder.setNodePos 200 80
hudBuilder.setNodeSize 80 16
hudBuilder.createTransformListNode Panel Items 5 5 50 50 2
hudBuilder.addTransformListNode Icon
""", encoding="utf-8")


def main():
    home = pathlib.Path.home()
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=os.environ.get("BF2_BLOOD_DATA", str(home / "Games/openbf2-blood/game/pr-gaza2")))
    ap.add_argument("--blood", default=os.environ.get("BLOOD") or shutil.which("blood"))
    ap.add_argument("--work", help="work folder outside repo")
    ap.add_argument("--skip-mutations", action="store_true")
    args = ap.parse_args()
    if not args.blood:
        sys.exit("compare.py: set BLOOD or put blood on PATH")

    keep = args.work is not None
    work = pathlib.Path(args.work or tempfile.mkdtemp(prefix="menu-parity-")).resolve()
    work.mkdir(parents=True, exist_ok=True)
    try:
        cpp_exe = compile_oracle(work)
        blood_exe = build_blood(args.blood, REPO / "blood", work / "blood-runner")

        pr_script = work / "pr_all_display.con"
        n_files = extract_all_pr_display_scripts(pathlib.Path(args.data), pr_script)
        stress_script = work / "stress.con"
        make_stress_script(stress_script)

        checks = [
            ("PR all scripts (all_visible=1)", pr_script, "pr-all", "1.0", "1"),
            ("PR all scripts (update delta=0.5)", pr_script, "pr-upd", "0.5", "0"),
            ("Made-up stress script (delta=0.5)", stress_script, "stress", "0.5", "0"),
        ]
        failed = False
        print(f"Extracted {n_files} Project Reality display scripts.")
        for label, sc, tag, delta, avis in checks:
            cases, diffs, first, tc, tb = run_pair(cpp_exe, blood_exe, sc, work, tag, delta, avis)
            print(f"[CLEAN] {label}: cases={cases}, diffs={diffs}, cpp={tc*1000:.1f}ms, blood={tb*1000:.1f}ms")
            if diffs > 0:
                print(f"  FIRST DIFF: {first}")
                failed = True

        if not args.skip_mutations:
            for mname, rel_file, old, new in MUTATIONS:
                mwork = work / f"mut-{mname}"
                ws = mwork / "blood"
                shutil.copytree(REPO / "blood/pkg/menu", ws / "pkg/menu",
                                ignore=shutil.ignore_patterns("check"))
                (ws / "workspace.blood").write_text('Workspace { members: ["pkg/*"] }\n')
                target = ws / rel_file
                src = target.read_text(encoding="utf-8")
                if src.count(old) != 1:
                    print(f"[MUTATION] {mname}: pattern not unique ({src.count(old)})")
                    failed = True
                    continue
                target.write_text(src.replace(old, new, 1), encoding="utf-8")
                mbin = build_blood(args.blood, ws, mwork / "blood-mut")
                sc = stress_script if mname in ("cull-fade", "blend-func") else pr_script
                avis = "0" if mname == "cull-fade" else "1"
                cases, diffs, first, _, _ = run_pair(cpp_exe, mbin, sc, mwork, mname, "0.5", avis)
                status = f"CAUGHT ({diffs} diffs)" if diffs > 0 else "MISSED!"
                print(f"[MUTATION] {mname}: {status}")
                if diffs == 0:
                    failed = True

        sys.exit(1 if failed else 0)
    finally:
        if not keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
