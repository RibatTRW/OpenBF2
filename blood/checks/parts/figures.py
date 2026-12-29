"""The HUD figures: blinking, colours, widescreen layout, occupied-vehicle node and data, kit
selection and the ammunition display state.

The same random scripts are played by the game's own HudBlinker family, HudColors tables,
HudWidescreen policy, BfOccupiedVehicleData, BfOccupiedVehicleNode, HudKitSelection, HudAmmo and
HudVehicleInformation (cpp/figures.cpp) and by pkg/menu/figures (programs/check_figures), and every field is printed
after every call. A case is one printed line. The names and numbers are made up here; no game file
is read.
"""
import itertools
import random
import struct
import time

import common
from parts import objects, terrain

NAME = "figures"
ENGINE = terrain.ENGINE
BFMEME = ENGINE / "External/BFMeme"
FLAGS = objects.FLAGS
INCLUDES = objects.INCLUDES
SOURCES = [
    "Menu/HudBlinker.cpp", "Menu/HudColors.cpp", "Menu/HudWidescreen.cpp", "Menu/HudKitSelection.cpp", "Menu/HudAmmo.cpp", "Menu/HudVehicleInformation.cpp", "Menu/HudVehicleFrontiers.cpp", "Core/StringUtil.cpp",
    "Menu/BfOccupiedVehicleData.cpp", "Menu/BfOccupiedVehicleNode.cpp",
    *(f"External/BFMeme/{f}" for f in (
        "Object.cpp", "TypeDescriptor.cpp", "Node.cpp", "Quad.cpp", "Effect.cpp", "Data.cpp",
        "Stream.cpp", "System.cpp", "NodeState.cpp", "NamedObjectRegistry.cpp", "Event.cpp",
        "Function.cpp", "Action.cpp", "../../Math/Vec3.cpp")),
]
COLOR_DAMAGE = ("pkg/menu/figures/colors.blood", "std.f32.from_bits(1059037088)", "std.f32.from_bits(1059037089)")
DAMAGES = {
    "blink": ("pkg/menu/figures/blink.blood", "b.direction = -b.direction", "b.direction = b.direction"),
    "widescreen": ("pkg/menu/figures/widescreen.blood",
                   "let widened = if logical > 800.0 { logical } else { 800.0 }",
                   "let widened = if logical > 800.0 { logical } else { 900.0 }"),
    "occupied": ("pkg/menu/figures/occupied.blood", "if icon > 7 { icon = 7 }", "if icon > 7 { icon = 6 }"),
    "kit": ("pkg/menu/figures/kit.blood", "k.selected_kit[1] = kit", "k.selected_kit[1] = kit + 1"),
    "ammo": ("pkg/menu/figures/ammo.blood", "a.field132 = clips > 1", "a.field132 = clips > 2"),
    "vehicle": ("pkg/menu/figures/vehicle.blood", "if v.show_info { v.field170 = 2 }", "if v.show_info { v.field170 = 1 }"),
}


def bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def fb(u):
    return struct.unpack("<f", struct.pack("<I", u & 0xFFFFFFFF))[0]


SPECIAL = [0.0, -0.0, 1.0, -1.0, 0.5, 0.3, 0.7, 0.15, 800.0, 1000.0, 1e9, float("nan"), float("inf"), -float("inf"),
           -4000.0, 4000.0, 1e-30]


def number(r):
    if r.random() < 0.6:
        return bits(r.choice(SPECIAL))
    if r.random() < 0.5:
        return bits(r.uniform(-2.0, 3.0))
    return r.randrange(0, 1 << 32)


def blink_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        count = r.randint(1, 4)
        kinds = []
        for _ in range(count):
            kind = r.choice("nnhf")
            smooth = 0
            if kind == "f":
                smooth = r.randrange(2)
                has_gate = r.randrange(2) if smooth else 0
                lines.append(f"f {has_gate} {r.randrange(2)} {r.randrange(2)} {r.randrange(2)} {number(r)} {number(r)} {smooth}")
            else:
                lines.append(f"{kind} {r.randrange(2)} {r.randrange(1, 4)} {number(r)} {number(r)} {number(r)} {number(r)} {r.randrange(2)}")
            kinds.append((kind, smooth))
        for _ in range(steps):
            op = r.random()
            i = r.randrange(count)
            if op < 0.5:
                lines.append(f"up {number(r)}")
            elif op < 0.65:
                lines.append(f"src {i} {number(r)}")
            elif op < 0.78:
                v = bits(r.choice([0.0, 1.0, 0.5, -0.25, 1.5]))
                lines.append(f"out {i} {v}")
            elif op < 0.9:
                floats = [k for k in range(count) if kinds[k][0] == "f" and kinds[k][1] == 1]
                if floats:
                    lines.append(f"gate {r.choice(floats)} {r.randrange(2)}")
            else:
                lines.append(f"up {bits(r.choice([0.0, 0.01, 1 / 30, 0.1, 0.5, 2.0]))}")
    return "\n".join(lines) + "\n"


NAMES = ["IngameHudRight", "BottomRightAnimateHud", "BottomRightStaticHud", "Chat", "IngameHudLeft",
         "BottomLeftStaticHud", "BottomLeftAnimateHud", "Ah1zTVFrame", "F15TVFrame", "F18TVFrame",
         "HavocTVFrame", "Su30TVFrame", "Su34TVFrame", "Z10TVFrame", "WhiteOutScreen", "TicketInfo",
         "WarningIcon", "CloseToMedic", "ParachuteIcon", "MinSizeMap", "VoipList", "IngameChatInput",
         "PlayerNames", "SomethingElse", "ItemSelectionHud", "WarningIconBackground",
         "CloseToMedicBackground", "CloseToRepairBackground", "CloseToRepair", "CloseToAmmoBackground",
         "CloseToAmmo", "CloseToMineBackground", "CloseToMine", "ParachuteBackground", "MedalArea",
         "MinSizeAlpha"]


def widescreen_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    paths = ["mods/bf2", "mods/bf2/", "MODS\\BF2", "/x/mods/bf2", "mods/bf2x", "mods/pr", "x/mods/bf2/",
             "C:\\Games\\BF2\\mods\\bf2\\", "mods/BF2\\", "mods/bf2/extra"]
    for _ in range(scenarios):
        lines.append("state")
        lines.append("policy")
        lines.append("mod " + r.choice(paths))
        lines.append("policy")
        for name in NAMES:
            lines.append("names " + name)
        lines.append("attach 1")
        lines.append(f"viewport 1 {bits(1920.0)} {bits(1080.0)}")
        for name in ("IngameHudLeft", "IngameHudRight", "Ah1zTVFrame", "SomethingElse",
                     "CloseToMine", "VoipList"):
            lines.append(f"bounds 1 {name} {number(r)} {number(r)} {number(r)} {number(r)}")
        lines.append("detach 1")
        ids = [0, 1, 2, -3]
        for _ in range(steps):
            op = r.random()
            i = r.choice(ids)
            if op < 0.2:
                lines.append(f"attach {i}")
            elif op < 0.3:
                lines.append(f"detach {i}")
            elif op < 0.55:
                pw = r.choice([0, -1, 1, 800, 1024, 1920, 2560, 3840, 1e-20, float("nan"), float("inf"), 1e38])
                ph = r.choice([0, -1, 1, 600, 768, 1080, 1440, 1600, 1e-20, float("nan"), float("inf"), 1e38])
                lines.append(f"viewport {i} {bits(pw)} {bits(ph)}")
            elif op < 0.65:
                lines.append(f"query {i}")
            elif op < 0.8:
                lines.append("names " + r.choice(NAMES))
            else:
                name = r.choice(NAMES)
                lines.append(f"bounds {i} {name} {number(r)} {number(r)} {number(r)} {number(r)}")
    return "\n".join(lines) + "\n"


def occupied_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    seats = [0, 1, 2, 5, -1]
    for _ in range(scenarios):
        has_name = r.randrange(2)
        name = r.choice(["seat", "Seat_1", "x"])
        lines.append(f"new {r.randrange(2)} {has_name} {name} {r.choice(seats)} {r.choice([0, 16, 32, -8])} {r.choice([0, 12, 24])}")
        for _ in range(steps):
            op = r.random()
            if op < 0.15:
                lines.append(f"icon {r.choice(seats + [-2, 7])} {r.choice([-5, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 99])}")
            elif op < 0.25:
                hn = r.randrange(2)
                lines.append(f"setname {hn} {r.choice(['a', 'ab', 'seat_2']) if hn else '-'}")
            elif op < 0.35:
                lines.append(f"setdata {r.randrange(2)}")
            elif op < 0.45:
                lines.append(f"int {r.randrange(4)} {r.choice([-100, -1, 0, 5, 40])}")
            elif op < 0.58:
                lines.append(f"bind {r.randrange(3)} {r.randrange(4)} {r.randrange(2)}")
            elif op < 0.85:
                hc = r.randrange(2)
                args = [number(r) for _ in range(5)]
                line = "paint " + " ".join(str(a) for a in args) + f" {hc}"
                if hc:
                    line += " " + " ".join(str(number(r)) for _ in range(5))
                lines.append(line)
            elif op < 0.93:
                lines.append("misc")
            else:
                lines.append("stream")
    return "\n".join(lines) + "\n"


def kit_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {} {} {} {} {} {}".format(
            r.randrange(2), r.randrange(2), r.randrange(2), r.choice([1, 2, 3, 4]),
            r.choice([-1, 0, 1, 2]), r.choice([0, 0, -1, 2]), r.choice([0, 1, 2, 3]),
            r.randrange(2), r.choice([0, 1, 2]), r.randrange(2)))
        for _ in range(steps):
            op = r.random()
            if op < 0.08:
                lines.append("reset")
            elif op < 0.16:
                lines.append("suicide")
            elif op < 0.25:
                lines.append(f"setspawn {r.choice([-8, -1, 0, 3, 7])}")
            elif op < 0.40:
                lines.append(f"selectkit {r.choice([0, 1, 2, 3, 4, 6])}")
            elif op < 0.52:
                lines.append(f"show {r.randrange(2)}")
            elif op < 0.68:
                lines.append(f"cycle {r.choice([1, 2, 4, 6])}")
            elif op < 0.80:
                lines.append(f"setdisp {r.choice([0, 1, 2])}")
            else:
                lines.append(f"selectteam {r.choice([-1, 0, 1, 2])}")
    return "\n".join(lines) + "\n"


def ammo_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {}".format(
            r.randrange(2), r.randrange(2), r.choice([0, 1, 3, 4, 5, 7, 8, 11, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 28, 30]),
            r.randrange(2), r.randrange(2)))
        lines.append(f"a4 {r.randrange(2)}")
        for _ in range(steps):
            op = r.random()
            if op < 0.16:
                lines.append(f"firerate {r.choice([-2, -1, 0, 1, 5, 9, 42])}")
            elif op < 0.32:
                lines.append(f"pclips {r.choice([-2, -1, 0, 1, 2, 3, 7])}")
            elif op < 0.48:
                lines.append(f"sclips {r.choice([-2, -1, 0, 1, 2, 3, 7])}")
            elif op < 0.66:
                lines.append(f"setmode {r.choice([0, 1, 2, 3, 5, 7, 8, 11, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 26, 27, 28, 30])}")
            elif op < 0.80:
                lines.append(f"hide {r.randrange(2)}")
            elif op < 0.92:
                lines.append(f"pointer {r.randrange(2)}")
            else:
                lines.append("sync")
        lines.append(f"f20 {r.choice([0, 1065353216, 1107296256, 1084227584, 3221225472, 1140555776])}")
        lines.append("sync")
        lines.append("sync")
        lines.append("pointer 1")
        lines.append("pointer 1")
    return "\n".join(lines) + "\n"


PIN_BOOL = ["field244", "field2ac", "field293", "player_health_show", "has_player",
            "has_soldier", "armor_present", "kit_present", "kit_hud_present", "pco_present",
            "face_present", "sprinting", "can_fire", "player_commander", "player_leader",
            "player_gasmask", "player_alive", "hud_commander_shown"]
PIN_FLOAT = ["field0bc", "player_health", "player_stamina", "night_vision_gauge",
             "armor_hp", "armor_max", "sprint_stamina", "player_nv_power"]


def vehicle_set(r, near):
    kind = r.random()
    if kind < 0.45:
        key = r.choice(PIN_BOOL)
        val = r.randrange(2)
        if key == "pco_present" and val:
            return [f"set pco_present 1", "set face_present 1"]
        if key == "face_present" and not val:
            return ["set face_present 0", "set pco_present 0"]
        return [f"set {key} {val}"]
    if kind < 0.85:
        key = r.choice(PIN_FLOAT)
        if key in ("armor_max", "field0bc") and r.random() < 0.5:
            v = bits(r.choice([0.0, 1.0, -1.0, 2.0, 0.3, 0.05, 0.7, 3.0, 1e9]))
        elif key in ("armor_hp", "player_health", "player_stamina", "night_vision_gauge", "sprint_stamina", "player_nv_power") and r.random() < 0.5:
            v = bits(r.choice([0.0, 0.05, 0.1, 0.3, 0.5, 0.7, 1.0, 1.5, 2.0, -1.0]))
        else:
            v = number(r)
        return [f"set {key} {v}"]
    if kind < 0.95:
        return [f"set player_squad {r.choice([-1, 0, 1, 2, 7])}"]
    return [f"set player_team {r.choice([0, 1, 2])}"]


def vinfo_set(r, near):
    kind = r.random()
    if kind < 0.45:
        key = r.choice(["is_default_vehicle", "root_pco_present", "arg_has_turret", "template_present",
                        "is_local_player", "display_selection_on_enter", "messages_present",
                        "vehicle_hud_present", "v_armor_present", "armor_show", "stamina_show",
                        "field020", "has_player", "field244", "field293", "sprinting"])
        if key == "template_present" and r.random() < 0.7:
            return ["set template_present 1"]
        return [f"set {key} {r.randrange(2)}"]
    if kind < 0.62:
        key = r.choice(["unknown28c", "armor_hp", "armor_max", "vehicle_stamina", "field018", "field01c", "sprint_stamina"])
        if key in ("armor_hp", "armor_max", "vehicle_stamina", "sprint_stamina") and r.random() < 0.6:
            v = bits(r.choice([0.0, 0.0, 0.05, 0.3, 0.5, 0.7, 1.0, 2.0, -0.5]))
        else:
            v = number(r)
        return [f"set {key} {v}"]
    if kind < 0.78:
        return ["set root_hud_name " + r.choice(["-", "tank", "jeep", "heli"])]
    if kind < 0.88:
        return ["set root_max_climb_speed " + str(r.choice([0, 1, 5, 10, 20, -3]))]
    if kind < 0.94:
        return ["set vehicle_icon " + r.choice(["-", "tank_icon", "a,b"])]
    return [f"set player_squad {r.choice([-1, 0, 1, 2])}", f"set player_team {r.choice([0, 1, 2])}"]


def vinfo_seats(r, near):
    lines = ["seat_clear"]
    for _ in range(r.randint(0, 4)):
        occupied = r.randrange(2)
        has_player = r.randrange(2) if occupied else 0
        is_local = r.randrange(2) if has_player else 0
        name = "-" if is_local else r.choice(["a", "bob", "carol"])
        squad = 0 if is_local else r.choice([0, 1, 2, 7])
        team = 0 if is_local else r.choice([0, 1, 2])
        ridden = r.randrange(2) if (has_player and r.random() < 0.5) else 0
        para = r.randrange(2) if ridden else 0
        has_obj = r.randrange(2)
        hud = r.randrange(2) if has_obj else 0
        ix = bits(r.choice([0.0, 1.0, 2.5, -1.5, 4.0]))
        iy = bits(r.choice([0.0, 0.0, 3.0, -2.0, 7.0]))
        lines.append(f"seat_add {occupied} {has_player} {is_local} {name} {squad} {team} {ridden} {para} {has_obj} {hud} {ix} {iy}")
    return lines


def display_set(r):
    key = r.choice(["field170", "has_player", "player_alive", "hud_commander_shown",
                    "hud_commander_mode", "hud_player_alive", "has_vehicle", "is_default_vehicle",
                    "vehicle_hud_present", "show_info", "vehicle_cid", "root_pco_present",
                    "parent_present", "parent_pco_present", "weapon_present", "weapon_flags",
                    "weapon_hud_present", "ducking", "field244", "field2ac", "cross_hair_mode",
                    "gui_true", "gui_false", "wgui_true", "wgui_false", "sprinting", "pco_present"])
    if key == "field170":
        return [f"set field170 {r.choice([0, 0, 1, 2, 3])}"]
    if key == "vehicle_cid":
        return [f"set vehicle_cid {r.choice([12345, 12345, 40006, 0])}"]
    if key == "weapon_flags":
        return [f"set weapon_flags {r.choice([0, 1, 2, 3])}"]
    if key == "cross_hair_mode":
        return [f"set cross_hair_mode {r.choice([0, 1, 2, 3])}"]
    if key in ("gui_true", "gui_false", "wgui_true", "wgui_false"):
        return [f"set {key} {r.choice([0, 1, 7, 9])}"]
    if key == "pco_present" and r.randrange(2):
        return ["set pco_present 1", "set face_present 1"]
    if key == "has_vehicle" and r.randrange(2):
        return ["set has_vehicle 1", "set template_present 1", "set kit_present 0", "set vehicle_cid 12345"]
    if key == "is_default_vehicle" and r.randrange(2):
        return ["set is_default_vehicle 1", "set kit_present 0"]
    return [f"set {key} {r.randrange(2)}"]


def post_set(r):
    key = r.choice(["has_player", "has_vehicle", "is_default_vehicle", "kit_present",
                    "kit_hud_present", "vehicle_hud_present", "show_info", "root_pco_present",
                    "parent_present", "parent_pco_present", "weapon_present", "weapon_hud_present",
                    "cam_present", "cam_hud_present", "map_present", "overhead_zoom_active",
                    "framework_present", "post_present", "game_present", "game_demo",
                    "use_selection_icons", "weapon_display_select", "player_overhead_cam",
                    "field244", "field2ac"])
    if key == "has_vehicle" and r.randrange(2):
        return ["set has_vehicle 1", "set template_present 1", "set vehicle_cid 12345"]
    if key == "kit_present" and r.randrange(2):
        return ["set kit_present 1"]
    if key == "vehicle_hud_present" and r.randrange(2):
        return ["set vehicle_hud_present 1", "set show_info 1"]
    if key == "post_present" and r.randrange(2):
        return ["set post_present 1"]
    if key == "has_player" and r.randrange(2):
        return ["set has_player 1"]
    if r.random() < 0.22:
        k = r.choice(["post_freq", "post_roll", "post_scale", "post_interference"])
        return [f"set {k} {number(r)}"]
    return [f"set {key} {r.randrange(2)}"]


def angle_set(r):
    key = r.choice(["has_player", "is_default_vehicle", "root_pco_present", "parent_present",
                    "parent_pco_present", "weapon_present", "physics_present", "max_climb_speed",
                    "unknown1dc", "elevation_speed_angle", "sea_level", "vel_x", "vel_y", "vel_z",
                    "weapon_m8", "weapon_m10"])
    if key in ("unknown1dc", "elevation_speed_angle", "sea_level", "vel_x", "vel_y", "vel_z",
               "weapon_m8", "weapon_m10"):
        return [f"set {key} {number(r)}"]
    if key == "max_climb_speed":
        return [f"set max_climb_speed {r.choice([1, 2, 5, 10, 20, -3, 100])}"]
    return [f"set {key} {r.randrange(2)}"]


def event_set(r):
    key = r.choice(["warning_present", "warning_type", "warning_state", "warning_icons",
                    "weapon_cid", "parent_cid", "parent_obj_present", "cross_occupant_mode",
                    "cross_can", "cross_cannot", "cross_timer", "cross_cross", "msg_present",
                    "msg_f00", "msg_f04", "msg_f08", "msg_f0c", "player_from_mode",
                    "field0a8", "field0ac", "field0b0", "field0b4", "field2a4", "field2a8",
                    "gui_index", "has_player", "has_vehicle", "primary_hud"])
    if key == "warning_icons":
        return ["set warning_icons " + r.choice(["-", "icon1", "a,b"])]
    if key == "weapon_cid":
        return [f"set weapon_cid {r.choice([38099, 38099, 38098])}"]
    if key == "parent_cid":
        return [f"set parent_cid {r.choice([38035, 38035, 38034])}"]
    if key == "cross_occupant_mode":
        return [f"set cross_occupant_mode {r.choice([0, 1, 2])}"]
    if key in ("cross_can", "cross_cannot", "field0a8", "field0ac", "field0b0", "gui_index"):
        return [f"set {key} {r.choice([-1, 0, 1, 2, 7])}"]
    if key in ("cross_timer", "cross_cross", "field0b4", "field2a4", "field2a8"):
        return [f"set {key} {number(r)}"]
    if key == "msg_present":
        return ["set msg_present 1"]
    if key in ("msg_f00", "msg_f04", "msg_f08", "msg_f0c"):
        vals = {"msg_f00": [0, 1, 65536, 0x10000], "msg_f04": [0, 7, 4294967295],
                "msg_f08": [0, 1, 2, 7], "msg_f0c": [0, 1, 3, 4]}
        return [f"set {key} {r.choice(vals[key])}"]
    if key == "player_from_mode":
        return [f"set player_from_mode {r.choice([0, 1, 1, 2])}"]
    if key == "has_vehicle" and r.randrange(2):
        return ["set has_vehicle 1", "set template_present 1", "set vehicle_cid 12345"]
    if key == "primary_hud" and r.randrange(2):
        return ["set vehicle_hud_present 1"]
    return [f"set {key} {r.randrange(2)}"]


def game_set(r):
    pick = r.randrange(14)
    if pick == 0:
        return ["set map_present " + r.choice(["0", "1"])]
    if pick == 1:
        return ["set map_expanded " + r.choice(["0", "1"])]
    if pick == 2:
        return [f"map_saved {r.randrange(10)} {r.choice([-1, 0, 1, 2, 5])}"]
    if pick == 3:
        return ["set vehicle_type " + str(r.choice([-2, -1, 0, 1, 2, 3, 5, 9, 40, 41]))]
    if pick == 4:
        return ["set paint " + r.choice(["0", "1"]), "set player_free_camera " + r.choice(["0", "1"])]
    if pick == 5:
        return [f"set local_id {r.choice([1, 2])}", f"set other_id {r.choice([1, 2])}"]
    if pick == 6:
        return [f"set event_player_mode {r.choice([0, 1, 1, 2])}"]
    if pick == 7:
        return [f"set player_from_mode {r.choice([0, 1, 1, 2])}"]
    if pick == 8:
        return ["set has_player " + r.choice(["0", "1"]), "set has_vehicle " + r.choice(["0", "1"])]
    if pick == 9:
        return ["set is_default_vehicle " + r.choice(["0", "1"]), "set template_present " + r.choice(["0", "1"])]
    if pick == 10:
        return ["set vehicle_hud_present " + r.choice(["0", "1"]), "set show_info " + r.choice(["0", "1"])]
    if pick == 11:
        return ["set warning_present " + r.choice(["0", "1"])]
    if pick == 12:
        return ["set hud_commander_shown " + r.choice(["0", "1"]), "set hud_commander_mode " + r.choice(["0", "1"])]
    return ["set field170 " + r.choice(["0", "1", "2"]), "set gui_index " + r.choice(["-1", "0", "1", "2"])]


def prox_set(r):
    key = r.choice(["has_player", "has_vehicle", "is_default_vehicle", "field293", "heal_tick",
                    "ammo_tick", "tick", "giving_ability", "repairing", "giving_replenish",
                    "kit_present", "ability_present", "heal_sound", "repair_sound", "ammo_sound",
                    "close_to_medic", "close_to_repair", "close_to_ammo"])
    if key in ("heal_tick", "ammo_tick", "tick"):
        return [f"set {key} {r.choice([0, 1, 14, 15, 16, 4294967294, 4294967295])}"]
    return [f"set {key} {r.randrange(2)}"]


def update_set(r):
    pick = r.randrange(23)
    if pick == 0:
        return ["set has_player " + r.choice(["0", "1"]), "set player_alive " + r.choice(["0", "1"])]
    if pick == 1:
        return ["set hud_player_alive " + r.choice(["0", "1"]), "set field294 " + r.choice(["0", "1"])]
    if pick == 2:
        return ["set bottom_left_vehicle_alpha " + str(bits(r.choice([0.0, 0.5, 1.0, -1.0])))
                + "", "set bottom_left_health_alpha " + str(bits(r.choice([0.0, 1.0])))]
    if pick == 3:
        return ["set is_default_vehicle " + r.choice(["0", "1"]), "set has_vehicle " + r.choice(["0", "1"])]
    if pick == 4:
        return ["set template_present 1", "set vinfo_present " + r.choice(["0", "1"])]
    if pick == 5:
        return ["set vehicle_hud_present " + r.choice(["0", "1"]), "set show_info " + r.choice(["0", "1"])]
    if pick == 6:
        return ["set root_hud_name " + r.choice(["-", "tank", "jeep"]), "set root_max_climb_speed " + r.choice(["0", "10", "50"])]
    if pick == 7:
        return ["set arg_has_turret " + r.choice(["0", "1"]), "set v_armor_present " + r.choice(["0", "1"])]
    if pick == 8:
        return ["set root_pco_present " + r.choice(["0", "1"]), "set parent_present " + r.choice(["0", "1"]), "set parent_pco_present " + r.choice(["0", "1"])]
    if pick == 9:
        return ["set weapon_present " + r.choice(["0", "1"]), "set weapon_hud_present " + r.choice(["0", "1"])]
    if pick == 10:
        return ["set camera_present " + r.choice(["0", "1"]), "set camera_view_mode " + r.choice(["-1", "0", "1", "2", "3"])]
    if pick == 11:
        cams = ["cam_m1", "cam_m8", "cam_m9", "cam_m10"]
        key = r.choice(cams)
        return [f"set {key} {bits(r.choice([0.0, 0.5, 1.0, -1.0]))}"]
    if pick == 12:
        return ["set kit_present " + r.choice(["0", "1"]), "set kit_hud_present " + r.choice(["0", "1"])]
    if pick == 13:
        return ["set field0b4 " + str(bits(r.choice([0.0, 0.1, 1.0, 5.0])))
                + "", "set field2a4 " + str(bits(r.choice([0.0, 0.5, 1.0, 3.0])))
                + "", "set field2a8 " + str(bits(r.choice([0.0, 1.0, 2.0])))]
    if pick == 14:
        return ["set cross_hair_mode " + r.choice(["0", "1", "2", "3"])]
    if pick == 15:
        return ["set field0a8 " + r.choice(["0", "1", "2"]), "set field0b0 " + r.choice(["0", "1", "2"]), "set gui_index " + r.choice(["0", "1", "2"])]
    if pick == 16:
        return ["set field0bc " + str(bits(r.choice([-1.0, 0.0, 0.5, 2.0]))), "set armor_hp " + str(bits(r.choice([0.0, 0.5, 1.0]))), "set armor_max " + str(bits(1.0))]
    if pick == 17:
        return ["set vehicle_cid " + str(r.choice([12345, 40006])), "set unknown28c " + str(bits(r.choice([0.0, 0.5, 1.0])))]
    if pick == 18:
        return ["set player_commander " + r.choice(["0", "1"]), "set player_leader " + r.choice(["0", "1"]), "set player_squad " + str(r.choice([0, 1, 2]))]
    if pick == 19:
        return ["set player_gasmask " + r.choice(["0", "1"]), "set sprinting " + r.choice(["0", "1"]), "set sprint_stamina " + str(bits(r.choice([0.0, 0.5, 1.0])))]
    if pick == 20:
        return ["set hud_commander_shown " + r.choice(["0", "1"]), "set player_nv_power " + str(bits(r.choice([0.0, 0.5, 1.0])))]
    if pick == 21:
        return ["init"]
    return ["set player_health_show " + r.choice(["0", "1"]), "set field170 " + r.choice(["0", "1", "2"])]


def vehicle_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    near = [-295.0, -137.0, 54.0, 0.0, 1.0, -1.0, 0.5, 0.25, 0.3, 0.7, 1e9, float("nan"), float("inf"), -float("inf"), 0.05]
    for _ in range(scenarios):
        lines.append("new")
        lines.append("world {} {} {} {} {} {} {}".format(
            r.randrange(2), r.choice([0, 1, 3, 4, 5, 9]), r.randrange(2), r.randrange(2),
            r.randrange(2), r.randrange(2), r.randrange(2)))
        kind = r.random()
        if kind < 0.30:
            lines.extend(vinfo_seats(r, near))
            for _ in range(r.randint(5, 12)):
                lines.extend(vinfo_set(r, near))
            vk = r.random()
            for _ in range(steps):
                x = r.random()
                if vk < 0.5:
                    if x < 0.45:
                        lines.append("vinfo {} {}".format(r.randrange(2), bits(r.choice([0.0, 0.1, 1.0, 5.0, 0.5, -2.0]))))
                    else:
                        lines.extend(vinfo_set(r, near))
                else:
                    if x < 0.45:
                        lines.append("soccupied")
                    else:
                        lines.extend(vinfo_set(r, near))
            continue
        if kind < 0.60:
            for _ in range(r.randint(4, 10)):
                lines.extend(vehicle_set(r, near))
            for _ in range(steps):
                if r.random() < 0.45:
                    lines.append("pinfo")
                else:
                    lines.extend(vehicle_set(r, near))
            continue
        if kind < 0.72:
            lines.append("set template_present 1")
            lines.append("set vinfo_present 1")
            lines.append("set root_pco_present 1")
            lines.append("set kit_present 0")
            lines.append("set has_vehicle 0")
            lines.extend(vinfo_seats(r, near)[:3])
            for _ in range(r.randint(5, 12)):
                lines.extend(post_set(r))
            for _ in range(steps):
                x = r.random()
                if x < 0.28:
                    lines.append("refresh")
                elif x < 0.62:
                    lines.append("postproc")
                elif x < 0.82:
                    lines.append("canselect {}".format(r.randrange(2)))
                else:
                    lines.extend(post_set(r))
            continue
        if kind < 0.82:
            lines.append("set template_present 1")
            if r.random() < 0.45:
                for _ in range(r.randint(6, 14)):
                    lines.extend(event_set(r))
                for _ in range(steps):
                    x = r.random()
                    if x < 0.55:
                        eid = r.choice([2, 3, 31, 44, 57, 58, 69, 79, 80, 81, 4, 50, 70])
                        if eid == 57 or eid == 58:
                            lines.append(f"hud_event {eid} {r.choice([1, 2, 3, -1])}")
                        elif eid == 69:
                            dropped = r.choice([-1, 1, 2])
                            if dropped != -1:
                                lines.append("set has_player 1")
                            lines.append(f"hud_event 69 {dropped}")
                        elif eid == 44:
                            present = 1 if r.random() < 0.85 else 0
                            f00 = r.choice([0, 1, 65536, 0x10000])
                            f04 = r.choice([0, 7, 4294967295])
                            f08 = r.choice([0, 1, 2, 7])
                            f0c = r.choice([0, 1, 3, 4])
                            lines.append(f"hud_event 44 {present} {f00} {f04} {f08} {f0c}")
                        else:
                            lines.append(f"hud_event {eid}")
                    else:
                        lines.extend(event_set(r))
            else:
                for _ in range(r.randint(8, 18)):
                    lines.extend(game_set(r))
                for _ in range(steps):
                    x = r.random()
                    if x < 0.12:
                        cat = r.choice([0, 0, 1, 2])
                        if cat == 0:
                            eid = r.choice([5, 4, 6])
                        elif cat == 1:
                            eid = r.choice([7, 10, 12])
                        else:
                            eid = r.choice([2, 3, 4, 31, 70])
                        lines.append(f"handle_event {cat} {eid}")
                    elif x < 0.62:
                        gid = r.choice([6, 8, 9, 11, 7, 10, 12])
                        if gid == 8:
                            lines.append(f"game_event 8 {r.choice([-1, 0, 1, 2])}")
                        else:
                            lines.append(f"game_event {gid}")
                    else:
                        lines.extend(game_set(r))
            continue
        if kind < 0.84:
            lines.append("set template_present 1")
            for _ in range(r.randint(6, 14)):
                lines.extend(prox_set(r))
            for _ in range(steps):
                if r.random() < 0.55:
                    lines.append("prox")
                else:
                    lines.extend(prox_set(r))
            continue
        if kind < 0.90:
            lines.append("set template_present 1")
            if r.random() < 0.6:
                lines.append("init")
            for _ in range(r.randint(10, 20)):
                lines.extend(update_set(r))
            for _ in range(steps):
                if r.random() < 0.6:
                    lines.append(f"update {bits(r.choice([0.0, 0.01, 0.1, 0.5, 1.0, 2.0, -0.5]))}")
                elif r.random() < 0.1:
                    lines.append("init")
                else:
                    lines.extend(update_set(r))
            continue
        if kind < 0.93:
            lines.append("seat_clear")
            for si in range(r.randint(0, 3)):
                lines.append("seat_add 0 0 0 - 0 1 0 0 1 0 0 0")
                for _ in range(r.randint(0, 3)):
                    mb = bits(r.choice([0.0, -0.0, 1.0, 2.5, 0.1]))
                    rb = number(r)
                    lines.append(f"sbundle {si} {mb} {rb}")
            for _ in range(r.randint(5, 12)):
                lines.extend(angle_set(r))
            for _ in range(steps):
                x = r.random()
                if x < 0.55:
                    present = 1 if r.random() < 0.9 else 0
                    m1 = bits(r.choice(near + [-2.0, 2.0, 5.0]))
                    m8 = number(r)
                    m9 = number(r)
                    m10 = number(r)
                    m13 = number(r)
                    lines.append(f"vangles {present} {m1} {m8} {m9} {m10} {m13}")
                else:
                    lines.extend(angle_set(r))
            continue
        if kind < 0.98:
            lines.append("set template_present 1")
            lines.append("set kit_present 0")
            for _ in range(r.randint(5, 12)):
                lines.extend(display_set(r))
            for _ in range(steps):
                x = r.random()
                if x < 0.32:
                    lines.append("hudmode")
                elif x < 0.64:
                    lines.append("guiindex")
                elif x < 0.80:
                    lines.append("applystate {}".format(r.choice([0, 1, 15, 2, 3])))
                else:
                    lines.extend(display_set(r))
            continue
        for _ in range(steps):
            op = r.random()
            if op < 0.30:
                vals = [bits(r.choice(near)) for _ in range(11)]
                lines.append("layout {} {} {} {} {} {} {} {} {} {} {} {} {} {} {}".format(
                    r.choice([-1, 0, 1, 2, 3]), r.choice([0, 1, 2]),*vals, r.choice([0, 1]),
                    bits(r.choice(near))))
            elif op < 0.45:
                lines.append("timer {} {} {} {}".format(r.randrange(2), number(r), number(r), number(r)))
            elif op < 0.62:
                lines.append("pangles 1 {} {} {} {} {}".format(r.randrange(2), number(r), number(r), number(r), number(r)))
            elif op < 0.82:
                lines.append("varmor {} {} {} {} {} {} {} {}".format(
                    r.randrange(2), number(r), number(r), r.randrange(2), r.randrange(2), number(r),
                    r.randrange(2), r.choice(["-", "a", "b,c"])))
            elif op < 0.86:
                lines.append(f"warn {r.choice([0, 1, 2, 3, 7])}")
            elif op < 0.90:
                lines.append("clear")
            elif op < 0.93:
                lines.append(f"reset {r.randrange(2)}")
            elif op < 0.95:
                lines.append(f"medic {r.randrange(2)}")
            elif op < 0.97:
                lines.append(f"repair {r.randrange(2)}")
            elif op < 0.99:
                lines.append(f"ammo {r.randrange(2)}")
            else:
                lines.append("gui")
        lines.append("clear")
        lines.append("reset 0")
        lines.append("clear")
    lines.extend([
        "new", "set template_present 1", "set vinfo_present 1", "set root_pco_present 1",
        "set has_player 1", "set player_alive 1", "set hud_player_alive 0",
        "set has_vehicle 1", "set is_default_vehicle 0", "set kit_present 1", "set kit_hud_present 1",
        "refresh",
        "new", "set template_present 1",
        "vangles 1 {} {} {} {} {}".format(bits(0.5), bits(1.0), bits(0.25), bits(0.0), bits(3.0)),
        "gui",
        "new", "set template_present 1", "set has_player 1", "set player_alive 1", "set hud_player_alive 0",
        "set has_vehicle 1", "set is_default_vehicle 1", "set player_health_show 1",
        "set player_commander 0", "set player_leader 0", "set player_squad 2", "set hud_commander_shown 0",
        "update {}".format(bits(0.1)),
        "new", "set template_present 1", "set has_player 1", "set player_alive 1", "set hud_player_alive 0",
        "set has_vehicle 1", "set is_default_vehicle 1", "set player_health_show 1",
        "set player_commander 1", "set player_leader 0", "set player_squad 1", "set hud_commander_shown 0",
        "update {}".format(bits(0.1)),
    ])
    return "\n".join(lines) + "\n"


SCRIPTS = {"blink": blink_script(41, 80, 30), "widescreen": widescreen_script(42, 40, 40),
           "occupied": occupied_script(43, 60, 30), "kit": kit_script(44, 40, 20),
           "ammo": ammo_script(45, 40, 30), "vehicle": vehicle_script(46, 30, 25)}


def play(program, args, out):
    started = time.monotonic()
    with open(out, "wb") as f:
        r = objects.subprocess.run([str(a) for a in (program, *args)], stdout=f, stderr=objects.subprocess.PIPE, timeout=300)
    if r.returncode:
        raise common.Failed(f"{program} stopped with {r.returncode}: {r.stderr.decode(errors='replace').strip()[-600:]}")
    return time.monotonic() - started


def check(ctx, damaged):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "figures"
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/figures.cpp", *(ENGINE / s for s in SOURCES)], FLAGS, engine,
                        includes=INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    mutations = [DAMAGES[mode] for mode in SCRIPTS] if damaged else []
    if damaged:
        mutations.append(COLOR_DAMAGE)
    tag = "damaged" if damaged else "clean"
    port = folder / f"check_figures-{tag}"
    if not port.exists():
        ctx.blood_build(ctx.workspace(f"figures-{tag}", mutations=mutations, programs=["check_figures"]),
                        "check_figures.main", port)
    lines = different = 0
    seconds = [0.0, 0.0]
    modes = [("colors", None)] + list(SCRIPTS.items())
    for mode, extra in modes:
        if extra is not None:
            steps = folder / f"{mode}.txt"
            steps.write_text(extra)
            args = [mode, str(steps)]
        else:
            steps = None
            args = [mode]
        files = [folder / f"{side}-{mode}-{tag}.out" for side in ("cpp", "blood")]
        seconds[0] += play(engine, args, files[0])
        seconds[1] += play(port, args, files[1])
        with open(files[0], "rb") as a, open(files[1], "rb") as b:
            for x, y in itertools.zip_longest(a, b):
                lines += 1
                different += x != y
    if not lines:
        raise common.Failed(f"{NAME}: nothing was printed")
    return [common.Row(NAME, "functions", lines, different, seconds[0] * 1e9 / lines, seconds[1] * 1e9 / lines,
                       "blinking, colours, widescreen layout, occupied vehicle data and node, kit selection, ammo and vehicle display state, every field after every call")]
