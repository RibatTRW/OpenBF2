#!/usr/bin/env python3
"""C++ vs Blood parity check for BF-27 text-names:
1. Letter places of 500 texts across real game fonts in all 19 languages (.dif and .font).
2. Tags of 20 recorded moments (soldiers, vehicles, control points, orders, UAVs, arrows, bars).
3. Deliberately damaged scratch copies for both packages, proving every check catches regressions.
"""
import argparse
import os
import pathlib
import random
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

REPO = pathlib.Path(__file__).resolve().parents[4]
ORACLE_CPP = pathlib.Path(__file__).resolve().parent / "oracle.cpp"

BLOOD_DRIVER = r'''
namespace check_text_names

fn read_bytes(path: str) -> Vec<u8> needs { std.sys.Fs } {
    std.sys.Fs.read(path) catch { _ => [] }
}

fn f32_bits(f: f32) -> u32 {
    let v = if f == 0.0 { 0.0f32 } else { f }
    std.f32.to_bits(v)
}

fn hex8(v: u32) -> str {
    let digits = "0123456789abcdef"
    let out = ""
    let shift: u32 = 28
    for _ in 0..8 {
        let nib = ((v >> shift) & 0xFu32).to_u64()
        let ch = digits[nib..(nib + 1)]
        out = "${out}${ch}"
        if shift >= 4 { shift -= 4 }
    }
    out
}

fn hex16(v: u64) -> str {
    let hi = ((v >> 32) & 0xFFFFFFFFu64).to_u32()
    let lo = (v & 0xFFFFFFFFu64).to_u32()
    "${hex8(hi)}${hex8(lo)}"
}

fn parse_i32_tok(s: str) -> i32 {
    let v = std.num.parse_i64(s) catch { _ => 0i64 }
    v.to_i32()
}

fn parse_u32_tok(s: str) -> u32 {
    let v = std.num.parse_i64(s) catch { _ => 0i64 }
    v.to_u32()
}

fn parse_f64_tok(s: str) -> f64 {
    std.num.parse_f64(s) catch { _ => 0.0 }
}

fn parse_f32_tok(s: str) -> f32 {
    parse_f64_tok(s).to_f32()
}

fn hex_to_str(h: str) -> str {
    if h == "-" { return "" }
    let bytes: Vec<u8> = []
    let i: u64 = 0
    while i + 1 < h.len() {
        let b0 = h.byte(i)
        let b1 = h.byte(i + 1)
        let hi = if b0 >= 97 { b0 - 87 } else if b0 >= 65 { b0 - 55 } else { b0 - 48 }
        let lo = if b1 >= 97 { b1 - 87 } else if b1 >= 65 { b1 - 55 } else { b1 - 48 }
        bytes.push((hi << 4) | lo)
        i += 2
    }
    std.text.from_utf8_lossy(bytes)
}

fn split_ws(s: str) -> Vec<str> {
    let out: Vec<str> = []
    let i: u64 = 0
    let n = s.len()
    while i < n {
        while i < n && (s.byte(i) == 32 || s.byte(i) == 9 || s.byte(i) == 10 || s.byte(i) == 13) { i += 1 }
        let start = i
        while i < n && s.byte(i) != 32 && s.byte(i) != 9 && s.byte(i) != 10 && s.byte(i) != 13 { i += 1 }
        if i > start { out.push(s[start..i].clone()) }
    }
    out
}

@overflow(wrap)
fn mix(h: u64, v: u32) -> u64 {
    (h ^ v.to_u64()) * 1099511628211u64
}

fn outln(s: str) needs { std.sys.Stdio } {
    std.sys.Stdio.write_out("${s}\n") catch { _ => {} }
}

fn run_text(spec_path: str) needs { std.sys.Fs, std.sys.Stdio } {
    let raw = std.text.from_utf8_lossy(read_bytes(spec_path))
    let toks = split_ws(raw)
    let cache: Map<str, text.DifFont> = Map.new()
    let pos: u64 = 0
    while pos < toks.len() {
        let cmd = toks[pos]
        pos += 1
        if cmd == "PORTED" {
            let path = toks[pos]; pos += 1
            let htxt = toks[pos]; pos += 1
            let pf = text.parse_ported(read_bytes(path))
            let txt = hex_to_str(htxt)
            let tw = pf.text_width(txt)
            let (adv, _) = pf.draw_to_texture_advance(16, txt)
            outln("P ${pf.height} ${pf.space_width} ${tw} ${adv}")
        } else if cmd == "DIF" {
            let path = toks[pos]; pos += 1
            let scale = parse_f32_tok(toks[pos]); pos += 1
            let vw = parse_f32_tok(toks[pos]); pos += 1
            let vh = parse_f32_tok(toks[pos]); pos += 1
            let box_w = parse_f32_tok(toks[pos]); pos += 1
            let align = parse_i32_tok(toks[pos]); pos += 1
            let scroll_idx = parse_u32_tok(toks[pos]); pos += 1
            let mx = parse_f32_tok(toks[pos]); pos += 1
            let my = parse_f32_tok(toks[pos]); pos += 1
            let n = parse_i32_tok(toks[pos]).to_u64(); pos += 1
            let units: Vec<u16> = []
            for _ in 0..n {
                units.push(parse_u32_tok(toks[pos]).to_u16())
                pos += 1
            }
            if !cache.contains_str(path) {
                let df = text.parse_dif(read_bytes(path))
                cache.insert(path.clone(), df)
            }
            let df = cache.get_cloned(path) ?? text.DifFont.new()
            df.set_viewport(vw, vh)
            df.set_scale(scale, scale)
            let st = text.SwiffText.new()
            st.configure(box_w, align)
            st.set_text(df, units)
            st.set_scroll_index(df, scroll_idx)
            let mat: [f32; 16] = [
                1.0, 0.0, 0.0, 0.0,
                0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0,
                mx, my, 0.0, 1.0,
            ]
            let quads = st.draw_quads(df, mat, 0xFFFFFFFFu32)
            let hash: u64 = 1469598103934665603u64
            for c in st.cells {
                hash = mix(hash, f32_bits(c.cell_left))
                hash = mix(hash, f32_bits(c.right))
                hash = mix(hash, f32_bits(c.left))
                hash = mix(hash, f32_bits(c.top))
            }
            for q in quads {
                hash = mix(hash, f32_bits(q.tl_x))
                hash = mix(hash, f32_bits(q.tl_y))
                hash = mix(hash, f32_bits(q.br_x))
                hash = mix(hash, f32_bits(q.br_y))
                hash = mix(hash, f32_bits(q.u1))
                hash = mix(hash, f32_bits(q.v1))
                hash = mix(hash, f32_bits(q.u2))
                hash = mix(hash, f32_bits(q.v2))
            }
            outln("D ${st.cells.len()} ${st.first_visible} ${st.visible_count} ${quads.len()} ${hex8(f32_bits(st.align_offset))} ${hex8(f32_bits(st.scroll_offset))} ${hex16(hash)}")
        }
    }
}

fn run_names(spec_path: str) needs { std.sys.Fs, std.sys.Stdio } {
    let raw = std.text.from_utf8_lossy(read_bytes(spec_path))
    let toks = split_ws(raw)
    let pos: u64 = 0
    let num_moments = parse_i32_tok(toks[pos]); pos += 1
    let mgr_time: f64 = 0.0
    for mi in 0..num_moments {
        let dt = parse_f64_tok(toks[pos]); pos += 1
        let vw = parse_f32_tok(toks[pos]); pos += 1
        let vh = parse_f32_tok(toks[pos]); pos += 1
        let circle_r = parse_f32_tok(toks[pos]); pos += 1
        let cam: [f32; 16] = [0.0; 16]
        for i in 0..16 { cam[i] = parse_f32_tok(toks[pos]); pos += 1 }
        let inv_v: [f32; 16] = [0.0; 16]
        for i in 0..16 { inv_v[i] = parse_f32_tok(toks[pos]); pos += 1 }
        let proj: [f32; 16] = [0.0; 16]
        for i in 0..16 { proj[i] = parse_f32_tok(toks[pos]); pos += 1 }
        let fog: [f32; 4] = [0.0; 4]
        for i in 0..4 { fog[i] = parse_f32_tok(toks[pos]); pos += 1 }
        let local_team = parse_i32_tok(toks[pos]); pos += 1
        let local_squad = parse_i32_tok(toks[pos]); pos += 1
        let local_cmd = parse_i32_tok(toks[pos]) != 0; pos += 1
        let local_fp = parse_i32_tok(toks[pos]) != 0; pos += 1
        let viewer_team = parse_i32_tok(toks[pos]); pos += 1
        let viewer_kit = parse_i32_tok(toks[pos]); pos += 1
        let viewer_over = parse_i32_tok(toks[pos]) != 0; pos += 1
        let demo = parse_i32_tok(toks[pos]) != 0; pos += 1
        let lvx = parse_f32_tok(toks[pos]); pos += 1
        let lvy = parse_f32_tok(toks[pos]); pos += 1
        let lvz = parse_f32_tok(toks[pos]); pos += 1
        let n_items = parse_i32_tok(toks[pos]); pos += 1

        let mgr = scene.NametagManager.new()
        mgr.time = mgr_time
        let subjects: Vec<scene.TagSubject> = []
        let text_advs: Vec<i32> = []
        for ii in 0..n_items {
            let kind_i = parse_i32_tok(toks[pos]); pos += 1
            let slot = parse_i32_tok(toks[pos]); pos += 1
            let pname = toks[pos]; pos += 1
            let team = parse_i32_tok(toks[pos]); pos += 1
            let squad = parse_i32_tok(toks[pos]); pos += 1
            let is_sl = parse_i32_tok(toks[pos]) != 0; pos += 1
            let is_cmd = parse_i32_tok(toks[pos]) != 0; pos += 1
            let rank = parse_i32_tok(toks[pos]); pos += 1
            let kit = parse_i32_tok(toks[pos]); pos += 1
            let is_sol = parse_i32_tok(toks[pos]) != 0; pos += 1
            let pose = parse_i32_tok(toks[pos]); pos += 1
            let vtype = parse_i32_tok(toks[pos]); pos += 1
            let vcat = parse_i32_tok(toks[pos]); pos += 1
            let use_p = parse_i32_tok(toks[pos]) != 0; pos += 1
            let mdown = parse_i32_tok(toks[pos]) != 0; pos += 1
            let prim = parse_i32_tok(toks[pos]) != 0; pos += 1
            let others = parse_i32_tok(toks[pos]); pos += 1
            let same_v = parse_i32_tok(toks[pos]) != 0; pos += 1
            let is_loc = parse_i32_tok(toks[pos]) != 0; pos += 1
            let in_fr = parse_i32_tok(toks[pos]) != 0; pos += 1
            let is_tgt = parse_i32_tok(toks[pos]) != 0; pos += 1
            let in_cn = parse_i32_tok(toks[pos]) != 0; pos += 1
            let los = parse_i32_tok(toks[pos]) != 0; pos += 1
            let is_uav = parse_i32_tok(toks[pos]) != 0; pos += 1
            let flags = parse_u32_tok(toks[pos]); pos += 1
            let px = parse_f32_tok(toks[pos]); pos += 1
            let py = parse_f32_tok(toks[pos]); pos += 1
            let pz = parse_f32_tok(toks[pos]); pos += 1
            let ox = parse_f32_tok(toks[pos]); pos += 1
            let oy = parse_f32_tok(toks[pos]); pos += 1
            let oz = parse_f32_tok(toks[pos]); pos += 1
            let vrad = parse_f32_tok(toks[pos]); pos += 1
            let fx = parse_f32_tok(toks[pos]); pos += 1
            let fy = parse_f32_tok(toks[pos]); pos += 1
            let fz = parse_f32_tok(toks[pos]); pos += 1
            let hp = parse_f32_tok(toks[pos]); pos += 1
            let arm = parse_f32_tok(toks[pos]); pos += 1
            let ammo = parse_i32_tok(toks[pos]); pos += 1
            let vpco = parse_i32_tok(toks[pos]) != 0; pos += 1
            let harm = parse_i32_tok(toks[pos]) != 0; pos += 1
            let tadv = parse_i32_tok(toks[pos]); pos += 1

            let kind = if kind_i == 0 { scene.TagKind.Player } else if kind_i == 1 { scene.TagKind.Order } else { scene.TagKind.Object }
            let item = scene.NametagItem.new(ii + 1, slot, kind)
            item.team = team
            item.flags = flags
            item.offset = scene.v3(ox, oy, oz)
            item.view_distance = if kind_i == 0 { 120.0 } else { 1200.0 }
            item.color_index = if kind_i == 1 { 0 } else if kind_i == 2 { 2 } else { -1 }
            item.last_sight_check_time = -10.0
            mgr.items.push(item)
            text_advs.push(tadv)
            subjects.push(scene.TagSubject {
                key: ii + 1, kind, exists: true, player_name: pname.clone(), team, squad_id: squad,
                is_squad_leader: is_sl, is_commander: is_cmd, rank, kit_type: kit, is_soldier: is_sol,
                pose, soldier_tag_offset: scene.v3(0.0, 2.0, 0.0), vehicle_radius: vrad,
                vehicle_type: vtype, vehicle_category: vcat, use_player_icon: use_p,
                is_free_camera: false, is_man_down: mdown, is_primary_occupant: prim,
                other_occupants: others, same_vehicle_as_local: same_v, is_local: is_loc,
                is_viewer: false, has_first_person: false, is_uav, is_holder_destroyed: false,
                position: scene.v3(px, py, pz), holder_position: scene.v3(0.0, 0.0, 0.0),
                forward: scene.v3(fx, fy, fz), in_frustum: in_fr, is_crosshair_target: is_tgt,
                in_view_cone: in_cn, los_clear: los, health_fraction: hp, armor_fraction: arm,
                ammo_status: ammo, is_vehicle_pco: vpco, has_armor: harm,
            })
        }
        let mv = scene.MomentView {
            frame_delta: dt, viewport_w: vw, viewport_h: vh, circle_radius: circle_r,
            camera_matrix: cam, inv_view_matrix: inv_v, proj_matrix: proj, fog_range: fog,
            local_exists: true, local_team, local_squad_id: local_squad, local_is_commander: local_cmd,
            local_first_person: local_fp, local_kit: viewer_kit, local_has_healing: viewer_kit == 5,
            local_has_ammo: viewer_kit == 3, local_vehicle_pos: scene.v3(lvx, lvy, lvz),
            viewer_exists: true, viewer_team, viewer_kit, viewer_overhead: viewer_over, is_demo_playback: demo,
        }
        mgr.update_moment(mv, subjects)
        mgr_time = mgr.time
        outln("M ${mi} ${hex8(f32_bits(mgr.pulse))}")
        for ii in 0..mgr.items.len() {
            let it = mgr.items[ii]
            let sidx = (it.tag_type * 64 + it.slot).to_u64()
            let tr = mgr.transformations[sidx]
            let q = scene.buffer_item_quads(it, text_advs[ii], vw, vh)
            let lbl = if it.name.len() == 0 { "-" } else { it.name }
            let arr_i: i32 = if it.arrow_mode { 1 } else { 0 }
            outln("I ${it.slot} ${it.distance} ${it.elevation_icon} ${it.icon} ${it.rank_icon} ${it.color_index} ${it.flags} ${arr_i} ${hex8(f32_bits(it.fade.value.to_f32()))} ${hex8(f32_bits(it.icon_rotation))} ${hex8(f32_bits(tr.x))} ${hex8(f32_bits(tr.y))} ${hex8(f32_bits(tr.z))} ${hex8(f32_bits(q.vertices[0].x))} ${hex8(f32_bits(q.vertices[5].x))} ${lbl}")
        }
    }
}

pub fn main() needs { std.sys.Env, std.sys.Fs, std.sys.Stdio } {
    let args = std.os.args()
    if args.len() < 2 { return }
    if args[0] == "text" { run_text(args[1]) }
    else if args[0] == "names" { run_names(args[1]) }
}
'''

BLOOD_APP_PKG = '''Package {
    name: "check_text_names"
    deps: [
        Dep { name: "text", source: .Path { path: "../../pkg/text" } },
        Dep { name: "scene", source: .Path { path: "../../pkg/scene" } },
    ]
}
'''


def build_text_spec(game_data: pathlib.Path, work: pathlib.Path) -> pathlib.Path:
    unpacked = work / "fonts"
    unpacked.mkdir(parents=True, exist_ok=True)
    font_zip = game_data / "mods/pr/content/fonts_client.zip"
    if not font_zip.is_file():
        font_zip = game_data / "mods/pr/content/bf2fonts_client.zip"
    dif_paths = []
    ported_paths = []
    with zipfile.ZipFile(font_zip) as z:
        by_lang = {}
        for name in sorted(z.namelist()):
            low = name.lower()
            if low.endswith(".dif"):
                lang = low.split("/")[0] if "/" in low else "root"
                by_lang.setdefault(lang, []).append(name)
            elif low.endswith(".font"):
                out = unpacked / low
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(z.read(name))
                ported_paths.append(out)
        # Pick up to 2 .dif files per language across ALL languages (19+ languages)
        for lang, names in sorted(by_lang.items()):
            for name in names[:2]:
                out = unpacked / name.lower()
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(z.read(name))
                dif_paths.append((lang, out))

    rng = random.Random(20261229)
    lines = []
    # 20 PortedFont (.font) texts
    sample_ascii = [
        "BF2Rebuilt", "Player 123", "[45m]  Alpha  [+2]", "A B C D E F",
        "   leading", "trailing   ", "0123456789", "Hello, World!",
        "!@#$%^&*()", "gaza_2", "", "X", "WIDE TEXT LINE 01", "a-b_c.d",
        "[0m]", "[300m]  SquadLeader", "MEDIC!", "AMMO", "REPAIR", "UAV-01"
    ]
    for i, s in enumerate(sample_ascii):
        pf = ported_paths[i % len(ported_paths)]
        hx = s.encode('latin1').hex() or "-"
        lines.append(f"PORTED {pf} {hx}")

    # 480 DifFont texts across all languages (total = 500 texts!)
    scales = [1.0, 1.25, 1.5, 1.875]
    viewports = [(800.0, 600.0), (1024.0, 768.0), (1280.0, 800.0), (1920.0, 1080.0)]
    dif_codes = {}
    for _, p in dif_paths:
        codes = []
        in_g = False
        for ln in p.read_text(errors="replace").splitlines():
            w = ln.strip().split()
            if not w:
                continue
            if w[0] == "glyphs":
                in_g = True
                continue
            if w[0] == "kerning":
                break
            if in_g and len(w) >= 9:
                try:
                    codes.append(int(w[0]))
                except ValueError:
                    pass
        dif_codes[p] = codes if codes else [32, 65, 66, 67]

    for i in range(480):
        lang, p = dif_paths[i % len(dif_paths)]
        codes = dif_codes[p]
        length = rng.randint(1, 24)
        units = []
        for j in range(length):
            r = rng.random()
            if r < 0.06:
                units.append(160)  # NBSP
            elif r < 0.10:
                units.append(65530)  # missing glyph
            else:
                units.append(rng.choice(codes))
        scale = scales[i % len(scales)]
        vw, vh = viewports[i % len(viewports)]
        box_w = float(rng.choice([40, 80, 160, 320, 600]))
        align = i % 3
        scroll_idx = rng.randint(0, length)
        mx = round(rng.uniform(-20.0, 400.0), 2)
        my = round(rng.uniform(0.0, 300.0), 2)
        u_str = " ".join(str(u) for u in units)
        lines.append(f"DIF {p} {scale} {vw} {vh} {box_w} {align} {scroll_idx} {mx} {my} {len(units)} {u_str}")

    spec = work / "text_spec.txt"
    spec.write_text("\n".join(lines) + "\n")
    return spec


def build_names_spec(work: pathlib.Path) -> pathlib.Path:
    rng = random.Random(20261230)
    lines = ["20"]
    # Identity-like camera + simple perspective projection
    cam = [1,0,0,0, 0,1,0,0, 0,0,1,0, 100,20,50,1]
    inv_v = [1,0,0,0, 0,1,0,0, 0,0,1,0, -100,-20,-50,1]
    proj = [1.2,0,0,0, 0,1.6,0,0, 0,0,1.001,1, 0,0,-0.1,0]
    fog = [0.0015, -0.0005, 0.05, 1.0]

    for mi in range(20):
        dt = 0.033 + 0.05 * (mi % 5)
        vw, vh = (1280.0, 720.0) if mi % 2 == 0 else (1920.0, 1080.0)
        circle_r = 0.65
        local_team = 1 if mi < 15 else 2
        local_squad = 2
        local_cmd = 1 if mi == 7 else 0
        local_fp = 1 if mi % 3 != 0 else 0
        viewer_team = local_team
        viewer_kit = [5, 3, 4, 1, 5][mi % 5]
        viewer_over = 1 if mi == 12 else 0
        demo = 1 if mi == 19 else 0
        lvx, lvy, lvz = 100.0 + mi * 2.0, 20.0, 50.0
        n_items = 6
        hdr = [
            f"{dt:.6f} {vw} {vh} {circle_r}",
            " ".join(str(x) for x in cam),
            " ".join(str(x) for x in inv_v),
            " ".join(str(x) for x in proj),
            " ".join(str(x) for x in fog),
            f"{local_team} {local_squad} {local_cmd} {local_fp} {viewer_team} {viewer_kit} {viewer_over} {demo}",
            f"{lvx} {lvy} {lvz} {n_items}",
        ]
        lines.append(" ".join(hdr))
        for ii in range(n_items):
            kind = 0 if ii < 4 else (1 if ii == 4 else 2)
            slot = ii
            pname = f"Unit_{mi}_{ii}"
            team = 1 if ii % 2 == 0 else 2
            squad = 2 if ii == 0 else (3 if ii == 1 else 0)
            is_sl = 1 if (ii == 1 and mi % 2 == 0) else 0
            is_cmd = 1 if (ii == 2 and mi % 4 == 0) else 0
            rank = (mi + ii) % 21
            kit = [5, 3, 4, 13][ii % 4]
            is_sol = 1 if ii != 2 else 0
            pose = (mi + ii) % 4
            vtype = (mi * 3 + ii) % 27
            vcat = ii % 4
            use_p = 1 if (mi + ii) % 7 == 0 else 0
            mdown = 1 if (ii == 3 and mi % 3 == 0) else 0
            prim = 0 if (ii == 2 and mi == 11) else 1
            others = (mi % 4) if ii == 2 else 0
            same_v = 1 if (ii == 0 and mi == 14) else 0
            is_loc = 1 if (ii == 0 and mi == 14) else 0
            in_fr = 0 if (ii == 0 and mi in (4, 5, 6)) else 1
            is_tgt = 1 if (ii == 3 and mi % 2 == 0) else 0
            in_cn = 1 if ii != 1 else (mi % 2)
            los = 1 if (mi + ii) % 3 != 0 else 0
            is_uav = 1 if (kind == 2 and mi % 3 == 0) else 0
            flags = 0x41F if kind == 0 else (0x40B9 if kind == 1 else (0x4001D if mi % 2 == 0 else 0x001F))
            # Put some behind camera for squad arrow mode
            pz = 30.0 if (ii == 0 and mi in (4, 5)) else 70.0 + ii * 35.0 + mi * 3.0
            px = 100.0 + (ii - 2) * 18.0 + rng.uniform(-5.0, 5.0)
            py = 20.0 + (ii - 2) * 3.5
            ox, oy, oz = 0.0, (1.5 if kind == 2 else 0.0), 0.0
            vrad = 4.2
            fx, fy, fz = 0.0, 0.0, 1.0
            if ii == 2:
                fx, fz = 0.70710678, 0.70710678
            hp = 0.35 if ii == 0 else 0.85
            arm = 0.30 if ii == 2 else 0.90
            ammo = 5 if ii == 1 else 14
            vpco = 1 if not is_sol else 0
            harm = 1
            tadv = 36 + ii * 7
            lines.append(
                f"{kind} {slot} {pname} {team} {squad} {is_sl} {is_cmd} {rank} {kit} {is_sol} {pose} "
                f"{vtype} {vcat} {use_p} {mdown} {prim} {others} {same_v} {is_loc} {in_fr} {is_tgt} "
                f"{in_cn} {los} {is_uav} {flags} {px:.3f} {py:.3f} {pz:.3f} {ox} {oy} {oz} {vrad} "
                f"{fx} {fy} {fz} {hp} {arm} {ammo} {vpco} {harm} {tadv}"
            )
    spec = work / "names_spec.txt"
    spec.write_text("\n".join(lines) + "\n")
    return spec


def build_blood_driver(blood_bin: str, work: pathlib.Path, name: str, mutations=()) -> pathlib.Path:
    ws = work / "ws" / name
    shutil.rmtree(ws, ignore_errors=True)
    ws.mkdir(parents=True)
    src = REPO / "blood"
    for part in ("pkg", "apps"):
        shutil.copytree(src / part, ws / part, ignore=shutil.ignore_patterns(".blood", "__pycache__"))
    shutil.copy(src / "workspace.blood", ws / "workspace.blood")
    app = ws / "apps/check_text_names"
    app.mkdir(parents=True)
    (app / "package.blood").write_text(BLOOD_APP_PKG)
    (app / "main.blood").write_text(BLOOD_DRIVER)
    for rel, old, new in mutations:
        p = ws / rel
        txt = p.read_text()
        assert txt.count(old) == 1, f"mutation target {old!r} in {rel} occurred {txt.count(old)} times"
        p.write_text(txt.replace(old, new))
    out = work / f"blood_{name}"
    r = subprocess.run([blood_bin, "build", "check_text_names.main", "-o", str(out)], cwd=ws, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"blood build {name} failed:\n{r.stderr}\n{r.stdout}")
    return out


def compare_outputs(cpp_out: str, blood_out: str, label: str):
    c_lines = cpp_out.strip().splitlines()
    b_lines = blood_out.strip().splitlines()
    diffs = 0
    first_diff = None
    for i in range(max(len(c_lines), len(b_lines))):
        cl = c_lines[i] if i < len(c_lines) else "<EOF>"
        bl = b_lines[i] if i < len(b_lines) else "<EOF>"
        if cl != bl:
            diffs += 1
            if first_diff is None:
                first_diff = (i + 1, cl, bl)
    return len(c_lines), diffs, first_diff


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--blood", default=os.environ.get("BLOOD", "blood"))
    ap.add_argument("--data", default=os.environ.get("BF2_BLOOD_DATA", str(pathlib.Path.home() / "Games/openbf2-blood/game/pr-gaza2")))
    ap.add_argument("--work", default="")
    args = ap.parse_args()

    work = pathlib.Path(args.work) if args.work else pathlib.Path(tempfile.mkdtemp(prefix="text_names_parity_"))
    work.mkdir(parents=True, exist_ok=True)

    # 1. Compile C++ oracle
    oracle_bin = work / "oracle"
    r = subprocess.run(["g++", "-O2", "-std=c++14", f"-I{REPO}", str(ORACLE_CPP), "-o", str(oracle_bin)], capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(f"g++ failed:\n{r.stderr}\n")
        return 1

    # 2. Build specs
    text_spec = build_text_spec(pathlib.Path(args.data), work)
    names_spec = build_names_spec(work)

    # 3. Build clean Blood driver
    blood_clean = build_blood_driver(args.blood, work, "clean")

    # 4. Run clean comparisons
    t0 = time.perf_counter()
    cpp_text = subprocess.check_output([str(oracle_bin), "text", str(text_spec)], text=True)
    cpp_text_ms = (time.perf_counter() - t0) * 1000.0
    t0 = time.perf_counter()
    blood_text = subprocess.check_output([str(blood_clean), "text", str(text_spec)], text=True)
    blood_text_ms = (time.perf_counter() - t0) * 1000.0
    tc, td, tfirst = compare_outputs(cpp_text, blood_text, "text")
    print(f"TEXT  (clean): cases={tc} diffs={td} cpp={cpp_text_ms:.1f}ms blood={blood_text_ms:.1f}ms")
    if tfirst:
        print(f"  first diff at line {tfirst[0]}:\n    C++  : {tfirst[1]}\n    Blood: {tfirst[2]}")

    t0 = time.perf_counter()
    cpp_names = subprocess.check_output([str(oracle_bin), "names", str(names_spec)], text=True)
    cpp_names_ms = (time.perf_counter() - t0) * 1000.0
    t0 = time.perf_counter()
    blood_names = subprocess.check_output([str(blood_clean), "names", str(names_spec)], text=True)
    blood_names_ms = (time.perf_counter() - t0) * 1000.0
    nc, nd, nfirst = compare_outputs(cpp_names, blood_names, "names")
    print(f"NAMES (clean): cases={nc} diffs={nd} cpp={cpp_names_ms:.1f}ms blood={blood_names_ms:.1f}ms")
    if nfirst:
        print(f"  first diff at line {nfirst[0]}:\n    C++  : {nfirst[1]}\n    Blood: {nfirst[2]}")

    if td != 0 or nd != 0:
        return 1

    # 5. Broken-on-purpose checks
    damages = [
        ("dif_nbsp", "text", [("pkg/text/dif.blood", "let k = if ch == 160 { 32u16 } else { ch }", "let k = ch")]),
        ("dif_snap", "text", [("pkg/text/dif.blood", "((pixel.to_f64() - 0.5) / scale.to_f64()).to_f32()", "((pixel.to_f64() + 0.5) / scale.to_f64()).to_f32()")]),
        ("ported_width", "text", [("pkg/text/ported.blood", "font.glyphs[idx] = PortedGlyph { u, v, width: right - left + 1.0 }", "font.glyphs[idx] = PortedGlyph { u, v, width: right - left }")]),
        ("names_pose", "names", [("pkg/scene/names.blood", "offset = v3(offset.x * 0.6, offset.y * 0.6, offset.z * 0.6)", "offset = v3(offset.x * 0.8, offset.y * 0.8, offset.z * 0.8)")]),
        ("names_fog", "names", [("pkg/scene/names.blood", "let vis = far_clamped.to_f64() - (nt * nt * nt)", "let vis = far_clamped.to_f64() - (nt * nt)")]),
        ("names_quad", "names", [("pkg/scene/names.blood", "let left = 0.0 - half_w - pixel_bias", "let left = 0.0 - half_w + pixel_bias")]),
    ]
    all_caught = True
    for dname, mode, muts in damages:
        drv = build_blood_driver(args.blood, work, dname, muts)
        spec = text_spec if mode == "text" else names_spec
        ref = cpp_text if mode == "text" else cpp_names
        out = subprocess.check_output([str(drv), mode, str(spec)], text=True)
        _, dd, _ = compare_outputs(ref, out, dname)
        status = f"CAUGHT ({dd} diffs)" if dd > 0 else "MISSED (0 diffs!)"
        print(f"DAMAGE {dname:14s}: {status}")
        if dd == 0:
            all_caught = False

    if not args.work:
        shutil.rmtree(work, ignore_errors=True)
    return 0 if all_caught else 1


if __name__ == "__main__":
    sys.exit(main())
