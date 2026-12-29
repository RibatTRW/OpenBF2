#!/usr/bin/env python3
"""Cameras, view modes, recoil and shake: blood/pkg/game/camera in Blood against the C++ camera classes.

The same random scripts are played by the game's own Camera, FreeCamera, OverheadCamera, CameraTemplate and
CameraSpring (camera.cpp) and by pkg/game (program/check_camera). After every step both print every compared
field, and a case is one printed line. The scripts and values are made up here; no game file is read.

    python3 blood/pkg/game/camera/check/check.py --work DIR --blood BLOOD [--stage cpp|program|clean|damage|all]
"""
import argparse
import itertools
import math
import os
import pathlib
import random
import shutil
import struct
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[4]
sys.path.insert(0, str(REPO / "blood" / "checks"))
import common  # noqa: E402

NAME = "cameras"
ENGINE = REPO / "Code" / "BF2"
FLAGS = ["-std=gnu++14", "-O2", "-g", "-w", "-fpermissive", "-fno-access-control", "-fno-strict-aliasing", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-ffp-contract=off", "-fno-omit-frame-pointer", "-fno-devirtualize",
         "-fno-devirtualize-speculatively", "-ffunction-sections", "-fdata-sections", "-DDEDICATED=0",
         "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1",
         "-DBF2_NATIVE_X87=1", "-D_ITERATOR_DEBUG_LEVEL=0", "-fms-extensions", "-pthread",
         f"-include{ENGINE}/Core/PlatformCompat.h", f"-include{ENGINE}/Core/BuildConfig.h"]
INCLUDES = [ENGINE, ENGINE / "External/python-embedded/linux", ENGINE / "External/python-embedded/py-src-2.3.4/Include"]
SOURCES = [
    *(f"Scene/Object/{f}.cpp" for f in ("ObjectManager", "ObjectCache", "ObjectUtil", "ObjectPredicator", "PlayerManager")),
    *(f"Game/Objects/{f}.cpp" for f in ("IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "Base/SimpleObject",
                                        "Base/SimpleObjectTemplate", "Base/Bundle", "Base/BundleTemplate",
                                        "CameraTemplate", "ICameraObject", "PerClassTemplateBodies",
                                        "Base/Camera", "Base/FreeCamera", "Game/OverheadCamera")),
    *(f"Core/{f}.cpp" for f in ("EventManager", "System", "Debug", "StringUtil", "SettingsRepostitory", "Globals")),
    "Animation/BoneAnimation/CameraSpring.cpp",
    "IO/Network/NetworkManager.cpp", "IO/Network/INetworkable.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp", "Math/Quat.cpp",
    "Game/Utility/Vars.cpp",
    "Game/GameServer/ServerInfo.cpp", "Game/Objects/RotationalBundleTemplate.cpp",
    "Game/Objects/Game/RotationalBundle.cpp"]
LINK = ["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"]

# For each camera function, one edit to Blood that changes its answer on an input the script generator makes.
# (function, file, old text, new text)
DAMAGES = [
    ("view_mode_of", "pkg/game/camera/camera.blood", "2 => .Nose, 3 => .Chase, 4 => .FrontChase,", "2 => .Nose, 3 => .FlyBy, 4 => .FrontChase,"),
    ("view_mode_number", "pkg/game/camera/camera.blood", "pub fn view_mode_number(m: ViewMode) -> i32 {\n    match m {\n        .FirstPerson => 0, .Inside => 1, .Nose => 2, .Chase => 3, .FrontChase => 4,", "pub fn view_mode_number(m: ViewMode) -> i32 {\n    match m {\n        .FirstPerson => 0, .Inside => 1, .Nose => 2, .Chase => 3, .FrontChase => 5,"),
    ("get_active_fov", "pkg/game/camera/camera.blood", "if get_view_mode(w, id) == .Inside { return get(w, id).template.inside_fov }\n    get(w, id).template.world_fov", "return get(w, id).template.inside_fov"),
    ("set_view_mode", "pkg/game/camera/camera.blood", "2 => { if !t.cvm_nose || !w.camera.allow_nose_cam { return false } }", "2 => { if !t.cvm_nose { return false } }"),
    ("reset_chase_camera", "pkg/game/camera/camera.blood", "w.camera.cameras[i].chase_distance = 0.0\n    w.camera.cameras[i].default_transformation", "w.camera.cameras[i].chase_distance = 0.5\n    w.camera.cameras[i].default_transformation"),
    ("reset_camera_view", "pkg/game/camera/camera.blood", "w.camera.cameras[i].previous_view_mode = .Inside\n    w.camera.cameras[i].dword200 = 0\n    w.camera.cameras[i].float208 = -1.0", "w.camera.cameras[i].previous_view_mode = .Inside\n    w.camera.cameras[i].dword200 = 0\n    w.camera.cameras[i].float208 = 0.0"),
    ("update_camera_view", "pkg/game/camera/camera.blood", "let i = edit(mut w, id)\n    w.camera.cameras[i].dword200 = 0\n    w.camera.cameras[i].float208 = -1.0\n    w.camera.cameras[i].dword204 = 0\n", "let i = edit(mut w, id)\n    w.camera.cameras[i].dword200 = 0\n    w.camera.cameras[i].float208 = -1.0\n    w.camera.cameras[i].dword204 = 1\n"),
    ("add_recoil_impulse", "pkg/game/camera/camera.blood", "w.camera.cameras[i].recoil_impulse_speed = speed", "w.camera.cameras[i].recoil_impulse_speed = speed * 2.0"),
    ("handle_explosion", "pkg/game/camera/camera.blood", "w.camera.cameras[i].explosion_shake_peak = amount", "w.camera.cameras[i].explosion_shake_peak = amount * 0.5"),
    ("update_camera_recoil", "pkg/game/camera/camera.blood", "w.camera.cameras[i].camera_recoil_x = dt * w.camera.cameras[i].recoil_impulse_speed * RECOIL_SPEED + w.camera.cameras[i].camera_recoil_x", "w.camera.cameras[i].camera_recoil_x = dt * w.camera.cameras[i].recoil_impulse_speed * RECOIL_SPEED * 0.5 + w.camera.cameras[i].camera_recoil_x"),
    ("update_camera_shake", "pkg/game/camera/camera.blood", "let phase = fmod(w.camera.cameras[i].speed_shake_time * SPEED_SHAKE_FREQUENCY, TWO_PI)", "let phase = 0.0f32"),
    ("close_vehicle_strength", "pkg/game/camera/camera.blood", "(VEHICLE_SHAKE_DISTANCE - std.f32.sqrt(dx * dx + dy * dy + dz * dz)) / VEHICLE_SHAKE_DISTANCE", "(VEHICLE_SHAKE_DISTANCE - std.f32.sqrt(dx * dx + dy * dy + dz * dz)) / VEHICLE_SHAKE_DISTANCE * 0.5"),
    ("set_close_vehicle_shakes", "pkg/game/camera/camera.blood", "w.camera.cameras[i].soldier_shake_x = x", "w.camera.cameras[i].soldier_shake_x = x * 0.5"),
    ("write_frame", "pkg/game/camera/camera.blood", "Frame { position, time: w.camera.cameras[i].frame_time }", "Frame { position, time: 0.0 }"),
    ("read_frame", "pkg/game/camera/camera.blood", "let blend = (w.camera.cameras[i].frame_time - current.time) / (next.time - current.time)", "let blend = 0.5f32"),
    ("view_frame", "pkg/game/camera/camera.blood", "m.m[12] = pos.x\n    m.m[13] = pos.y\n    m.m[14] = pos.z\n    w.camera.cameras[edit(mut w, id)].default_transformation = m", "m.m[12] = pos.x + 1.0\n    m.m[13] = pos.y\n    m.m[14] = pos.z\n    w.camera.cameras[edit(mut w, id)].default_transformation = m"),
    ("set_recording_valid", "pkg/game/camera/camera.blood", "w.camera.cameras[i].recording_valid = valid", "w.camera.cameras[i].recording_valid = !valid"),
    ("get_transformation", "pkg/game/camera/camera.blood", ".Inside | .FirstPerson => trans_inside(mut w, id),", ".Inside | .FirstPerson => trans_chase(mut w, id, dt, false),"),
    ("trans_inside", "pkg/game/camera/camera.blood", "if ground > m.m[13] { m.m[13] = ground }", "if ground > m.m[13] { m.m[13] = ground + 1.0 }"),
    ("trans_nose", "pkg/game/camera/camera.blood", "m.m[13] += nose.y", "m.m[13] += nose.y + 1.0"),
    ("trans_chase", "pkg/game/camera/camera.blood", "w.camera.cameras[i].chase_distance = desired_distance", "w.camera.cameras[i].chase_distance = desired_distance + 1.0"),
    ("trans_fly_by", "pkg/game/camera/camera.blood", "let scale = 0.40000001 * w.camera.cameras[id.at].float1bc", "let scale = 0.2 * w.camera.cameras[id.at].float1bc"),
    ("trans_trace", "pkg/game/camera/camera.blood", "x: w.camera.cameras[i].trace_ahead.x + here.x - origin.x", "x: w.camera.cameras[i].trace_ahead.x - here.x - origin.x"),
    ("get_transformation_death", "pkg/game/camera/camera.blood", "w.camera.cameras[i].death_radius = 0.5", "w.camera.cameras[i].death_radius = 1.0"),
    ("get_transformation_follow_player", "pkg/game/camera/camera.blood", "    absolute_of(mut w, id)\n}\n\n// OverheadCamera.", "    game.IDENTITY\n}\n\n// OverheadCamera."),
    ("reset_trace_camera", "pkg/game/camera/camera.blood", "w.camera.cameras[i].bool1f0 = true", "w.camera.cameras[i].bool1f0 = false"),
    ("implicit_euler_spring", "pkg/game/camera/camera.blood", "s.position = dt * (initial_velocity + result)", "s.position = dt * initial_velocity"),
    ("overhead_handle_input", "pkg/game/camera/camera.blood", "w.camera.cameras[i].pan_state.x += y * step", "w.camera.cameras[i].pan_state.x += y * step * 2.0"),
    ("get_max_speed", "pkg/game/camera/camera.blood", "get(w, id).speed_scale * get(w, id).template.follow_stiffness", "get(w, id).speed_scale * get(w, id).template.follow_stiffness * 0.5"),
    ("overhead_pan", "pkg/game/camera/camera.blood", "y += height", "y += height * 0.5"),
    ("spring_merge", "pkg/game/camera/camera.blood", "if !spring_is_zero(other.amplitude) { a.amplitude = other.amplitude }", ""),
    ("spring_is_zero", "pkg/game/camera/camera.blood", "std.f32.abs(v.x) <= FLT_EPSILON && std.f32.abs(v.y) <= FLT_EPSILON", "std.f32.abs(v.x) < 0.0 && std.f32.abs(v.y) <= FLT_EPSILON"),
    ("normalize", "pkg/game/camera/camera.blood", "let inv = 1.0 / std.f32.sqrt(ls)\n            return game.Vec3", "let inv = 0.5 / std.f32.sqrt(ls)\n            return game.Vec3"),
    ("look_at", "pkg/game/camera/camera.blood", "f[2] = f[9] * up.x - up.y * f[8]", "f[2] = -f[9] * up.x + up.y * f[8]"),
    ("slerp", "pkg/game/camera/camera.blood", "first = (std.f64.sin(((1.0f32 - t) * stored).to_f64()) * inverse.to_f64()).to_f32()\n        second = (std.f64.sin((stored * t).to_f64()) * inverse.to_f64()).to_f32()", "first = 1.0f32 - t\n        second = t"),
    ("fmod", "pkg/game/camera/camera.blood", "x - q.to_f32() * y", "x + q.to_f32() * y"),
]


def bits(f):
    return str(struct.unpack("<I", struct.pack("<f", f))[0])


def script(seed=20261229, blocks=90):
    r = random.Random(seed)

    def val(scale=4.0):
        return bits(r.choice([0.0, 1.0, -1.0, 0.5, r.uniform(-scale, scale)]))

    def vec(scale=4.0):
        return " ".join(val(scale) for _ in range(3))

    def place():
        a, b, c = r.uniform(-math.pi, math.pi), r.uniform(-math.pi, math.pi), r.uniform(-0.5, 0.5)
        ca, sa, cb, sb, cc, sc = math.cos(a), math.sin(a), math.cos(b), math.sin(b), math.cos(c), math.sin(c)
        m = [cb * cc, sa * sb * cc - ca * sc, ca * sb * cc + sa * sc,
             cb * sc, sa * sb * sc + ca * cc, ca * sb * sc - sa * cc,
             -sb, sa * cb, ca * cb]
        return " ".join(bits(f) for f in m) + " " + vec(30.0)

    def speed_vec():
        a, b = r.uniform(-math.pi, math.pi), r.uniform(-0.6, 0.6)
        m = r.choice([0.0, 0.5, 1.5, 4.0, 9.0, 15.0])
        return " ".join(bits(f) for f in (m * math.cos(a) * math.cos(b), m * math.sin(b), m * math.sin(a) * math.cos(b)))

    def look_line(tag, force=0):
        return f"mode {tag} {force}"

    def full_modes(everything):
        out = []
        if everything:
            out.append(f"extern {place()}")
            for m in [0, 1, 2, 3, 4, 5, 6, 7, 3, 4, 0]:
                out.append(f"mode {m} {r.randint(0, 1)}")
                out.append(f"fov")
                out.append(f"trans {bits(r.choice([-1.0, 0.0, 0.016, 0.1, 0.5, 1.0, 2.0]))}")
                if m == 5:
                    out.append(f"recording 1")
                    out.append(f"trans {bits(r.choice([0.016, 0.1, 1.0]))}")
                    out.append(f"recording 0")
                    out.append(f"trans 0.1")
                if m == 6:
                    out.append(f"trans 0.1")
                    out.append(f"trans 0.5")
        else:
            for _ in range(r.randint(2, 5)):
                m = r.randint(0, 7)
                out.append(f"mode {m} {r.randint(0, 1)}")
                out.append(f"trans {bits(r.choice([-1.0, 0.0, 0.016, 0.1, 0.5, 1.0, 2.0]))}")
                out.append("fov")
        return out

    def frames_op():
        return [
            f"setframe {bits(0.0)}",
            f"writeframe {vec(10.0)} {bits(1.0)}",
            f"setframe {bits(1.0)}",
            f"writeframe {vec(10.0)} {bits(1.0)}",
            f"setframe {bits(r.choice([0.0, 0.25, 0.5, 0.75, 1.0, 2.0]))}",
            "readframe",
            "readframe",
            "viewframe",
            f"recording {r.randint(0, 1)}",
        ]

    def shake_op(soldier):
        return [
            f"shakefields {bits(r.uniform(-0.8, 0.8))} {bits(r.uniform(-0.8, 0.8))} {bits(r.uniform(0, 2))}",
            f"shake {bits(r.choice([0.016, 0.05, 0.1, 0.2]))} {1 if soldier else 0} {speed_vec()}",
            f"shake {bits(r.choice([0.016, 0.05, 0.1]))} {1 if soldier else 0} {speed_vec()}",
        ]

    def spring_step():
        return (f"springstep {bits(r.choice([0.016, 0.05, 0.1]))} {bits(r.uniform(0.5, 5.0))} "
                f"{bits(r.uniform(0.1, 2.0))} {bits(r.uniform(-3.0, 3.0))} {bits(r.uniform(-3.0, 3.0))}")

    def slerp_op():
        qa = " ".join(bits(r.uniform(-1.0, 1.0)) for _ in range(4))
        qb = " ".join(bits(r.uniform(-1.0, 1.0)) for _ in range(4))
        return f"slerp {qa} {qb} {bits(r.choice([0.0, 0.25, 0.5, 0.75, 1.0]))}"

    lines = []
    for block in range(blocks):
        everything = block % 3 == 0
        kind = "vehicle" if everything else r.choice(["vehicle", "vehicle", "vehicle", "free", "overhead", "vehicle-spring"])
        if kind == "vehicle-spring":
            lines.append("new")
            lines.append(spring_step())
            lines.append("slerp 0 0 0 1065353216 0 1065353216 0 0 " + bits(0.5))
            lines.append(slerp_op())
            for who in ("a", "b"):
                for f in ("amplitude", "zoom", "stiff", "move", "hit", "fire"):
                    lines.append(f"springset {who} {f} {vec()}")
                lines.append(f"springset {who} look {val()} {val()}")
            for _ in range(8):
                if r.random() < 0.5:
                    who = r.choice(["a", "b"])
                    what = r.choice(["amplitude", "zoom", "stiff", "move", "hit", "fire"])
                    # Sometimes write zeros so merge keeps the old value.
                    lines.append(f"springset {who} {what} {vec() if r.random() < 0.7 else ' '.join(bits(0.0) for _ in range(3))}")
                else:
                    who = r.choice(["a", "b"])
                    lines.append(f"springset {who} look {val() if r.random() < 0.7 else bits(0.0)} {val() if r.random() < 0.7 else bits(0.0)}")
                lines.append("springmerge")
                lines.append(f"springshow {r.choice(['a', 'b'])}")
            continue
        soldier = kind == "vehicle" and r.random() < 0.5
        lines.append("new")
        lines.append("root " + place() + " " + bits(r.choice([0.0, 1.5, 2.0, 7.25])))
        lines.append("child " + place() + (" 1" if soldier else " 0"))
        flags = {f: (1 if everything else r.randint(0, 1)) for f in ("inside", "chase", "flyby", "trace", "extern", "front", "nose")}
        flags["inside"] = 1
        for flag in ("inside", "chase", "flyby", "trace", "extern", "front", "nose"):
            lines.append(f"tset {flag} {flags[flag]}")
        lines.append(f"tset allownose {1 if everything else r.randint(0, 1)}")
        lines.append(f"tset allowexternal {1 if everything else r.randint(0, 1)}")
        lines.append(f"tset worldfov {bits(r.uniform(0.4, 2.5))}")
        lines.append(f"tset insidefov {bits(r.uniform(0.4, 2.5))}")
        lines.append(f"tset stiff {bits(r.choice([0.5, 1.0, 2.0, 0.1, 4.0]))}")
        lines.append(f"tset cdist {bits(r.uniform(-2, 8))}")
        lines.append(f"tset cangle {bits(r.uniform(-1.2, 1.2))}")
        lines.append(f"tset coffset {vec(2.0)}")
        lines.append(f"tset nosepos {vec(2.0)}")
        lines.append(f"tset mouselook {r.randint(0, 1)}")
        lines.append(f"tset sensitivity {bits(r.uniform(-0.5, 0.5))}")
        if everything or r.random() < 0.5:
            lines.append(f"tset shakestart {bits(r.choice([0.5, 2.0, 4.0]))}")
            lines.append(f"tset shakemax {bits(r.choice([4.0, 9.0, 12.0]))}")
        else:
            lines.append(f"tset shakestart {bits(0.0)}")
            lines.append(f"tset shakemax {bits(0.0)}")
        lines.append(f"tset ground {bits(r.choice([0.0, 3.0, 7.0, 16.0, 60.0]))}" if not everything or block % 2 == 0 else f"tset ground {bits(r.choice([200.0, 400.0]))}")
        lines.append(f"tset water {bits(r.uniform(0.0, 30.0))}")
        lines.append(f"tset mapdim {r.choice([512, 1024, 2048])}")
        lines.append(f"tset exacttime {bits(r.uniform(0, 5000))}")
        lines.append(f"cam {kind}")
        if kind == "vehicle":
            if everything:
                lines.extend(full_modes(True))
                lines.append("recoil " + bits(r.uniform(0.1, 5.0)) + " " + bits(r.uniform(0.01, 1.0)))
                lines.append(f"ru {bits(0.05)}")
                lines.append(f"explode {bits(r.uniform(0.1, 20.0))}")
                lines.extend(shake_op(soldier))
                lines.append(f"setframe {bits(0.5)}")
                lines.append("writeframe " + vec(10.0) + " " + bits(1.0))
                lines.extend(frames_op())
                lines.append(spring_step())
                lines.append(spring_step())
                lines.append("slerp 0 0 0 1065353216 0 1065353216 0 0 " + bits(0.5))
                lines.append("slerp 0 0 0 1065353216 0 3212836864 0 0 " + bits(0.25))
                lines.append(slerp_op())
                lines.append(slerp_op())
                lines.append(f"updateview {r.randint(0, 1)}")
                lines.append(f"resetview {r.randint(0, 1)}")
                lines.append("closestrength " + vec(10.0) + " " + vec(10.0))
            else:
                for _ in range(r.randint(4, 12)):
                    op = r.choice(["mode", "trans", "fov", "frame", "recoil", "explode", "shake", "view", "reset", "extern", "updateview"])
                    if op == "mode":
                        lines.append(f"mode {r.randint(0, 7)} {r.randint(0, 1)}")
                    elif op == "trans":
                        lines.append(f"trans {bits(r.choice([-1.0, 0.0, 0.016, 0.1, 0.5, 1.0, 2.0]))}")
                    elif op == "fov":
                        lines.append("fov")
                    elif op == "frame":
                        lines.extend(frames_op())
                    elif op == "recoil":
                        lines.append(f"recoil {bits(r.uniform(0.1, 5.0))} {bits(r.uniform(0.01, 1.0))}")
                        lines.append(f"ru {bits(r.choice([0.016, 0.05, 0.1]))}")
                    elif op == "explode":
                        lines.append(f"explode {bits(r.uniform(0.1, 20.0))}")
                    elif op == "shake":
                        lines.extend(shake_op(soldier))
                    elif op == "view":
                        lines.append(f"recording {r.randint(0, 1)}")
                    elif op == "reset":
                        lines.append(f"resetview {r.randint(0, 1)}")
                    elif op == "extern":
                        lines.append(f"extern {place()}")
                        lines.append(f"mode 7 {r.randint(0, 1)}")
                    elif op == "updateview":
                        lines.append(f"mode {r.randint(0, 7)} {r.randint(0, 1)}")
                        lines.append(f"updateview {r.randint(0, 1)}")
                lines.append("mode 1 1")
                lines.append(f"trans {bits(0.05)}")
            lines.append("fov")
            lines.append("trans 0.016")
        elif kind == "free":
            lines.append("freefields " + vec(5.0) + " " + bits(2.0) + " " + vec(10.0))
            lines.append("resettrace")
            lines.append("freeview 6")
            lines.append(f"trans {bits(0.05)}")
            lines.append(f"trans {bits(0.1)}")
            lines.append("followid 42")
            lines.append("freeview 6")
            lines.append(f"trans {bits(0.05)}")
            for _ in range(r.randint(3, 8)):
                op = r.choice(["free", "trans", "fov", "follow", "resettrace"])
                if op == "free":
                    if r.random() < 0.7:
                        lines.append(f"freefields {vec(5.0)} {bits(r.choice([0.5, 2.0, 6.0, 20.0]))} {vec(10.0)}")
                    lines.append("resettrace")
                    lines.append(f"freeview {r.choice([1, 2, 3, 4, 5, 6, 6])}")
                elif op == "follow":
                    lines.append(r.choice([
                        "follow 0 0 2 0",
                        "follow 0 0 1 2 5 2 1 0 6 2 1 0",
                        "follow 0 0 1 0 5 1 1 0 6 1 1 0",
                    ]))
                elif op == "resettrace":
                    lines.append("resettrace")
                elif op == "trans":
                    lines.append(f"trans {bits(r.choice([-1.0, 0.016, 0.05, 0.1, 1.0, 3.0]))}")
                else:
                    lines.append("fov")
            lines.append("trans 0.1")
            lines.append("follow 0 0 1 2 5 1 1 0 6 1 1 0")
            lines.append("follow 0 0 1 3 5 1 1 0 6 1 1 0 7 1 1 0")
        elif kind == "overhead":
            lines.append(f"overfields {bits(r.uniform(0.2, 3.0))} {r.randint(0, 3)}")
            for _ in range(r.randint(4, 10)):
                op = r.choice(["over", "trans", "fov", "pan", "reset"])
                if op == "over":
                    if r.random() < 0.5:
                        lines.append(f"overinput {bits(r.choice([0.016, 0.05]))} {bits(r.uniform(-1.5, 1.5))} {r.randint(0, 1)} "
                                     f"{bits(r.uniform(-1.5, 1.5))} {r.randint(0, 1)}")
                    else:
                        lines.append(f"overinput {bits(r.choice([0.016, 0.05, 0.2]))} {bits(r.choice([0.0, 1.0, -1.0]))} 1 "
                                     f"{bits(r.choice([0.0, 1.0, -1.0]))} 1")
                elif op == "pan":
                    lines.append(f"overpan {bits(r.uniform(-2000, 2000))} {bits(r.uniform(-2000, 2000))} {bits(r.choice([-1.0, 0.016, 0.05, 0.1]))}")
                elif op == "trans":
                    lines.append(f"trans {bits(r.choice([0.0, 0.016, 0.5]))}")
                elif op == "fov":
                    lines.append("fov")
                else:
                    lines.append(f"overpan 0 0 {bits(-1.0)}")
            lines.append("trans 0.05")
    return "\n".join(lines) + "\n"

def workspace(ctx, mutations):
    ws = ctx.work / "ws" / ("damaged" if mutations else "clean")
    shutil.rmtree(ws, ignore_errors=True)
    ws.mkdir(parents=True)
    source = REPO / "blood"
    for part in ("pkg", "apps"):
        shutil.copytree(source / part, ws / part, ignore=shutil.ignore_patterns(".blood", "__pycache__"))
    shutil.copy(source / "workspace.blood", ws / "workspace.blood")
    shutil.copytree(HERE / "program" / "check_camera", ws / "apps" / "check_camera")
    for path, old, new in mutations:
        file = ws / path
        text = file.read_text()
        if text.count(old) != 1:
            raise common.Failed(f"the damage for {path} no longer applies: {old!r} occurs {text.count(old)} times")
        file.write_text(text.replace(old, new))
    return ws


def compile_cpp(ctx):
    """Builds the C++ harness, recompiling only sources whose bytes changed since the last run."""
    import hashlib
    folder = ctx.work / "cameras"
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "camera"
    objdir = folder / "camera.o"
    objdir.mkdir(exist_ok=True)
    sources = [HERE / "camera.cpp", *(ENGINE / s for s in SOURCES)]
    objects, changed = [], False
    for i, source in enumerate(sources):
        obj = objdir / f"{i}-{pathlib.Path(source).stem}.o"
        stamp = objdir / f"{i}.sha"
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        if not obj.exists() or (stamp.exists() and stamp.read_text() != digest):
            ctx.run(["nice", "-n", "15", ctx.cxx, *FLAGS, *[f"-I{inc}" for inc in INCLUDES], "-c", source, "-o", obj], cwd=REPO)
            stamp.write_text(digest)
            changed = True
        elif not stamp.exists():
            if source.name == "camera.cpp":
                ctx.run(["nice", "-n", "15", ctx.cxx, *FLAGS, *[f"-I{inc}" for inc in INCLUDES], "-c", source, "-o", obj], cwd=REPO)
                changed = True
            stamp.write_text(digest)
        objects.append(obj)
    if changed or not engine.exists():
        ctx.run(["nice", "-n", "15", ctx.cxx, "-no-pie", *objects, *LINK, "-o", engine])
    return engine


def build_blood(ctx, mutations, tag):
    port = ctx.work / "cameras" / f"check_camera-{tag}"
    port.unlink(missing_ok=True)
    ctx.blood_build(workspace(ctx, mutations), "check_camera.main", port)
    return port


def play(ctx, program, script_path, out_path, timeout=120):
    started = time.monotonic()
    r = subprocess.run([str(program), str(script_path)], capture_output=True, text=True, errors="replace", timeout=timeout)
    with open(out_path, "w") as f:
        f.write(r.stdout)
    if r.returncode != 0:
        raise common.Failed(f"{program.name} ended {r.returncode}: {(r.stderr or r.stdout).strip().splitlines()[-3:]}")
    return time.monotonic() - started


def compare_outputs(a_path, b_path):
    lines = different = 0
    first = None
    with open(a_path, "rb") as a, open(b_path, "rb") as b:
        for i, (x, y) in enumerate(itertools.zip_longest(a, b), 1):
            lines += 1
            if x != y:
                different += 1
                if first is None:
                    first = (i, x, y)
    return lines, different, first


def run(ctx, damaged=False, stages=("all",), damages=None):
    script_path = ctx.work / "cameras" / "script.txt"
    script_path.parent.mkdir(parents=True, exist_ok=True)
    script_path.write_text(script())
    if "cpp" in stages or "all" in stages:
        engine = compile_cpp(ctx)
        if "cpp" in stages:
            out = ctx.work / "cameras" / "smoke.cpp.out"
            play(ctx, engine, script_path, out)
            print(f"cpp ready: {len(open(out).read().splitlines())} lines")
            return []
    if "program" in stages:
        port = build_blood(ctx, [], "clean")
        out = ctx.work / "cameras" / "smoke.blood.out"
        play(ctx, port, script_path, out)
        print(f"blood ready: {len(open(out).read().splitlines())} lines")
        return []
    rows = []
    if "clean" in stages or "all" in stages:
        engine = compile_cpp(ctx)
        port = build_blood(ctx, [], "clean")
        cpp_out = ctx.work / "cameras" / "clean.cpp.out"
        blood_out = ctx.work / "cameras" / "clean.blood.out"
        t0 = play(ctx, engine, script_path, cpp_out)
        t1 = play(ctx, port, script_path, blood_out)
        lines, different, first = compare_outputs(cpp_out, blood_out)
        print(f"clean: {lines} lines, {different} differences, cpp {t0:.2f}s blood {t1:.2f}s")
        if first:
            print(f"first difference at line {first[0]}:\n  cpp:   {first[1]!r}\n  blood: {first[2]!r}")
        rows.append(common.Row(NAME, "functions", lines, different, t0 * 1e9 / lines, t1 * 1e9 / lines,
                               "view modes, transformations, recoil, shake, frames and springs on made-up scripts"))
        if "clean" in stages:
            return rows
    if "damage" in stages or "all" in stages:
        engine = compile_cpp(ctx)
        missed = []
        clean_out = ctx.work / "cameras" / "clean.cpp.out"
        if not clean_out.exists():
            play(ctx, engine, script_path, clean_out)
        for i, (fn, file, old, new) in enumerate(damages if damages is not None else DAMAGES):
            port = build_blood(ctx, [(file, old, new)], f"d{i}")
            out = ctx.work / "cameras" / f"damage-{i}.out"
            play(ctx, port, script_path, out)
            lines, different, _ = compare_outputs(clean_out, out)
            ok = different > 0
            print(f"damage {fn}: {'caught' if ok else 'MISSED'} ({different}/{lines})")
            if not ok:
                missed.append(fn)
            port.unlink(missing_ok=True)
        if missed:
            raise common.Failed(f"damage missed in {', '.join(missed)}")
    return rows


def check(ctx, damaged):
    try:
        return run(ctx, damaged=damaged)
    except common.Failed as error:
        return [common.Row(NAME, "functions", note=str(error))]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--work", required=True)
    parser.add_argument("--blood", default=os.environ.get("BLOOD", "blood"))
    parser.add_argument("--stage", default="all", choices=["all", "cpp", "program", "clean", "damage"])
    parser.add_argument("--only-damage", help="one function name to damage")
    args = parser.parse_args()
    work = pathlib.Path(args.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    ctx = common.Ctx(work=work, data=work / "data", blood=args.blood)
    try:
        rows = run(ctx, stages=(args.stage,))
    except common.Failed as error:
        print(f"failed: {error}")
        return 1
    if rows and rows[0].differences:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
