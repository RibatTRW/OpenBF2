"""The display manager: page mode, configuration, events, pointer state and viewport of BF2HudManager.

The same random script is played by the game's own BF2HudManager (cpp/D6.cpp) and by
pkg/menu/manager (programs/check_D6), and every field is printed after every call. The owners the
manager reaches through (HudInformationAdapter, HudRadio, EventManager, CommanderToolsManager) are
stands in the C++ harness; the mode, configuration, state, token, radio, event-table, order-colour
and viewport logic are the manager's own.
"""
import random
import re
import shutil
import time

import common
from parts import terrain, tests

NAME = "D6"
ENGINE = terrain.ENGINE
FLAGS = [*terrain.FLAGS, "-fpermissive", f"-include{ENGINE}/Core/BuildConfig.h",
         f"-include{ENGINE}/Core/PlatformCompat.h"]
INCLUDES = [ENGINE]
SOURCE_FILES = [
    str(common.CHECKS / "cpp" / "D6.cpp"),
]
# Every BF2HudManager source is linked because the class's key function and therefore its vtable
# live in one of them; the virtual methods reached by the script need real slots.
SOURCES = sorted(str(p.relative_to(common.REPO / "Code/BF2"))
                 for p in (common.REPO / "Code/BF2/Menu").glob("BF2HudManager*.cpp")) + [
    "Menu/HudBlinker.cpp",
    "Core/EventManager.cpp",
]

# A damaged package for the part's own tests: the cursor scale divides by 300 instead of 600.
# The function damages below replace each function's body with a wrong one (or, for the
# constructors, one default); the listed one-line breaks probe subtler single conditions.
OWN_DAMAGE = ("pkg/menu/manager/viewport.blood",
              "let k = fit(output_w, output_h).h / 600u32",
              "let k = fit(output_w, output_h).h / 300u32")

EXTRA_DAMAGES = [
    ("pkg/menu/manager/state.blood", "if mode == get_mode(m) { return }", "if false { return }"),
    ("pkg/menu/manager/state.blood", "if save_previous { m.prev = m.mode }", "if save_previous { m.prev = m.mode + 1 }"),
    ("pkg/menu/manager/state.blood", "mode == 17 || mode == 18", "mode == 17"),
    ("pkg/menu/manager/state.blood", "m.adapter != 0 && m.adapter_commander_show", "m.adapter != 0 || m.adapter_commander_show"),
    ("pkg/menu/manager/state.blood", "!r.enabled && !r.active", "!r.enabled || !r.active"),
    ("pkg/menu/manager/state.blood", "if !(value < comparison) { [other_r, other_g, other_b, other_a] }",
     "if true { [other_r, other_g, other_b, other_a] }"),
    ("pkg/menu/manager/state.blood", "mode == 27 || mode == 21 || mode == 16 || mode == 20 || mode == 19",
     "mode == 27 || mode == 21 || mode == 16 || mode == 20"),
    ("pkg/menu/manager/viewport.blood", "if k != 0u32 { k } else { 1u32 }", "if k != 0u32 { k + 1u32 } else { 1u32 }"),
    ("pkg/menu/manager/viewport.blood", "y: (output_h - h) / 2u32", "y: (output_h - h) / 2u32 + 1u32"),
    ("pkg/menu/manager/events.blood", 'm.events.push("2:1:ECHudHECloseToControlPoint")',
     'm.events.push("2:0:ECHudHECloseToControlPoint")'),
    ("pkg/menu/manager/state.blood", "m.order_col_b = 1.0", "m.order_col_b = 0.0"),
]

MODES = list(range(0, 32))
INTS = [0, 1, 2, 3, 5, 9, 10, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
        -1, -7, 7, 64, 100, 250, 640, 1024, 1920]
FLOATS = ["0.0", "0.5", "1.0", "1.25", "2.0", "-1.5", "-0.25", "3.75", "100.0", "0.1"]
WORDS = ["box", "crate", "echo", "alpha", "Bravo", "12", "hud"]

CALLS = [
    "setPointerSize", "setCommMouseSensitivity", "setPointerMouseSensitivity", "setCommPos", "setCommSize",
    "setCommMousePos", "setSpottedMenuPos", "setSpottedMenuSize", "setSpottedMousePos", "setMaximumNrOfCPs",
    "getMaximumNrOfCPs", "getPaint", "getUpdate", "getEditData", "getStringData", "setMode", "toggleMode",
    "toggleHudMode", "isSquadMode", "getMode", "getPreviousMode", "unknown1E8", "isCommanderShown",
    "wasCommanderMode", "isCommanderMode", "isScoreboardMode", "isOrderMode", "setSpottedMenuActive",
    "activateRadio", "resetRadio", "updateRadioMode", "getFlag229", "getFlag22A", "setFlagE7",
    "isSquadRenameActive", "setSquadRenameActive", "isSquadCreateActive", "setSquadCreateActive",
    "getSquadText", "setFlagE6", "setSatelliteEnabled", "getSatelliteEnabled", "setUAVEnabled",
    "getUAVEnabled", "setArtilleryEnabled", "getArtilleryEnabled", "setSatelliteAvailability",
    "getSatelliteAvailability", "setArtilleryAvailability", "getArtilleryAvailability", "setUAVAvailability",
    "getUAVAvailability", "setVehicleDropAvailability", "getVehicleDropAvailability", "isSayAllActive",
    "isSayTeamActive", "isSaySquadActive", "getChatFlag089", "tickChatHook", "setMenuLoading", "isMenuLoading",
    "setSpottedObjectId", "setSpottedPosition", "setAimThreshold", "updateOrderPositionColor", "updateOrderPositionColor", "isPointerEnabled", "disablePointer",
    "setPaint", "setUpdate", "refresh", "hasActiveMenu", "queueConsoleCommand", "addTextureAtlas", "getSystem",
    "getQuestionManager", "getBuilder", "getScoreboard", "getVoip", "getVoteMap", "getSquadRadio",
    "getVehicleRadio", "getInfantryRadio", "getSquadLeaderRadio", "getCommanderRadio", "getKitSelection",
    "getInformationAdapter", "getAmmo", "getVehicleInformation", "getMap", "getSquad", "getCommander",
    "getMessages", "selectBoolColor", "selectFloatColor", "enablePointer", "unignorePlayer", "isPlayerIgnored",
    "setSquadOrder",
]

OWNERS = ["map", "builder", "question", "kit", "score", "voip", "votemap", "ammo", "vehicleinfo", "loading",
          "squad", "commander", "chatleft", "chat", "messages", "init"]
RADIO_OWNERS = ["radio_infantry", "radio_vehicle", "radio_squad", "radio_leader", "radio_commander"]
FIELDS = ["mode", "prev", "sqtxt", "f350", "f354", "f358", "f35c", "oid", "onet", "oflag", "sayall", "sayteam", "saysquad", "rename", "create", "fe6", "fe7", "paint", "upd",
          "loading", "f2fc", "c089", "f300", "f328", "f240", "f241", "f242", "f244", "f228", "f229", "f22a"]
BOOL_FIELDS = {"sayall", "sayteam", "saysquad", "rename", "create", "fe6", "fe7", "paint", "upd", "loading",
               "f2fc", "c089", "f240", "f241", "f242", "f228", "f229", "f22a", "f35c", "oflag"}


class Script:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []

    def w(self):
        return self.r.choice(WORDS)

    def i(self):
        return self.r.choice(INTS) if self.r.random() < 0.7 else self.r.randint(-50, 2000)

    def setup(self):
        r = self.r
        self.lines.append("owner adapter 1")
        for o in OWNERS:
            self.lines.append(f"owner {o} {r.choice([0, 0, 1, 2, 3, 7, 11])}")
        for o in RADIO_OWNERS:
            self.lines.append(f"owner {o} {r.choice([0, 1, 2, 3, 4, 5])}")
        self.lines.append(f"abool {r.randrange(2)}")
        for t in range(1, 6):
            self.lines.append(f"radio {t} {r.randrange(2)} {r.randrange(2)}")
        for f in r.sample(FIELDS, r.randint(3, 7)):
            if f == "sqtxt":
                self.lines.append(f"field sqtxt {self.w()}")
            elif f in BOOL_FIELDS:
                self.lines.append(f"field {f} {r.randrange(2)}")
            elif f in ("f300", "f350", "f354", "f358"):
                self.lines.append(f"field {f} {r.choice(FLOATS)}")
            elif f == "onet":
                self.lines.append(f"field onet {r.randrange(65536)}")
            elif f == "oid":
                self.lines.append(f"field oid {self.i()}")
            else:
                self.lines.append(f"field {f} {self.i()}")
        for _ in range(r.randint(0, 3)):
            self.lines.append(f"ignore_add {r.randint(0, 5)}")
        self.lines.append("ignore_add 2")
        self.lines.append("call isPlayerIgnored 2")
        self.lines.append("call unignorePlayer 2")

    def call(self, name):
        r, w = self.r, self.w
        if name in ("setPointerSize", "setCommSize", "setSpottedMenuSize"):
            return f"call {name} {self.i()} {self.i()}"
        if name in ("setCommPos", "setCommMousePos", "setSpottedMenuPos", "setSpottedMousePos"):
            return f"call {name} {self.i()} {self.i()}"
        if name in ("setCommMouseSensitivity", "setPointerMouseSensitivity", "setMaximumNrOfCPs"):
            return f"call {name} {self.i()}"
        if name == "getEditData" or name == "getStringData":
            return f"call {name} {r.randrange(5)}"
        if name == "setMode":
            return f"call setMode {r.choice(MODES)} {r.randrange(2)}"
        if name == "toggleMode":
            return f"call toggleMode {r.choice(MODES)} {r.choice(MODES)}"
        if name == "toggleHudMode":
            return f"call toggleHudMode {r.choice(MODES)}"
        if name == "isCommanderMode":
            return f"call isCommanderMode {r.choice(MODES)}"
        if name == "activateRadio":
            return f"call activateRadio {r.randrange(6)}"
        if name == "resetRadio":
            return f"call resetRadio {r.randint(1, 5)}"
        if name in ("setFlagE7", "setSquadRenameActive", "setSquadCreateActive", "setFlagE6",
                    "setSatelliteEnabled", "setUAVEnabled", "setArtilleryEnabled", "setMenuLoading", "setPaint",
                    "setUpdate"):
            return f"call {name} {r.randrange(2)}"
        if name in ("setSatelliteAvailability", "setArtilleryAvailability", "setUAVAvailability",
                    "setVehicleDropAvailability", "setAimThreshold"):
            return f"call {name} {r.choice(FLOATS)}"
        if name == "setSpottedObjectId":
            return f"call setSpottedObjectId {self.i()}"
        if name == "setSpottedPosition":
            return f"call setSpottedPosition {r.choice(FLOATS)} {r.choice(FLOATS)} {r.choice(FLOATS)}"
        if name == "enablePointer":
            return f"call enablePointer {self.i()} {r.randrange(30)}"
        if name == "updateOrderPositionColor":
            return f"call updateOrderPositionColor {r.choice(FLOATS)} {r.choice(FLOATS)} {r.choice(FLOATS)}"
        if name in ("unignorePlayer", "isPlayerIgnored"):
            return f"call {name} {r.randint(0, 5)}"
        if name == "setSquadOrder":
            pts = [r.choice(["1.0", "1.25", "2.0", "3.75", "0.0", "-1.5"]) for _ in range(9)]
            pts[0] = r.choice(["1.0", "1.25", "2.0", "3.75"])
            return f"call setSquadOrder {self.i()} {r.randrange(65536)} {' '.join(pts)} {r.randrange(2)}"
        if name == "tickChatHook":
            return f"call tickChatHook {r.choice(FLOATS)}"
        if name == "queueConsoleCommand":
            return f"call queueConsoleCommand {w()}"
        if name == "addTextureAtlas":
            return f"call addTextureAtlas {r.choice(['box', 'crate', 'box', w()])}"
        if name == "selectBoolColor":
            return "call selectBoolColor %d %d %s" % (r.randrange(2), r.randrange(2),
                                                      " ".join(r.choice(FLOATS) for _ in range(8)))
        if name == "selectFloatColor":
            a = r.choice(FLOATS)
            b = a if r.random() < 0.34 else r.choice(FLOATS)
            return "call selectFloatColor %s %s %s" % (a, b, " ".join(r.choice(FLOATS) for _ in range(8)))
        return f"call {name}"

    def scenario(self):
        r = self.r
        self.lines.append("new")
        self.setup()
        if r.random() < 0.8:
            self.lines.append("events")
        order = CALLS[:]
        r.shuffle(order)
        step = 0
        for name in order:
            self.lines.append(self.call(name))
            step += 1
            if step % 7 == 0:
                # a setup change in the middle of the calls
                self.lines.append(f"owner radio_infantry {r.choice([0, 1, 2])}")
                self.lines.append(f"abool {r.randrange(2)}")
                self.lines.append(f"field mode {r.choice(MODES)}")
                self.lines.append(f"radio {r.randint(1, 5)} {r.randrange(2)} {r.randrange(2)}")
        for _ in range(3):
            w = r.randrange(600, 4000)
            h = r.randrange(400, 2400)
            self.lines.append(f"viewport {w} {h}")
            if r.random() < 0.4:
                self.lines.append("events")


def edges(s):
    """Fixed setup reaching every true branch of the display manager's predicates and getters."""
    L = s.lines.append
    L("new")
    L("owner adapter 0")
    L("call getInformationAdapter")
    L("owner adapter 1")
    L("abool 1")
    L("call enablePointer 7 0")
    L("call isPointerEnabled")
    L("call setSquadCreateActive 1")
    L("call setSquadRenameActive 1")
    L("call setFlagE7 1")
    L("call setFlagE6 1")
    L("field mode 5")
    L("call setMode 5 0")
    for mode in range(32):
        L(f"field mode {mode}")
        L(f"field prev {mode}")
        L("call isSquadMode")
        L("call wasCommanderMode")
        L("call isScoreboardMode")
        L("call isOrderMode")
        L(f"call isCommanderMode {mode}")
        L("call unknown1E8")
        L("call isCommanderShown")
    L("field prev 15")
    L("field sayall 1")
    L("field mode 9")
    L("call isCommanderMode 9")
    L("field mode 1")
    L("call hasActiveMenu")
    L("field mode 0")
    L("call hasActiveMenu")
    for key, getter in (("sayall", "isSayAllActive"), ("sayteam", "isSayTeamActive"),
                        ("saysquad", "isSaySquadActive"), ("rename", "isSquadRenameActive"),
                        ("create", "isSquadCreateActive"), ("f229", "getFlag229"),
                        ("f22a", "getFlag22A"), ("c089", "getChatFlag089")):
        L(f"field {key} 1")
        L(f"call {getter}")
    L("field sqtxt alpha")
    L("call getSquadText")
    for setter, getter in (("setSatelliteEnabled", "getSatelliteEnabled"),
                           ("setUAVEnabled", "getUAVEnabled"),
                           ("setArtilleryEnabled", "getArtilleryEnabled"),
                           ("setMenuLoading", "isMenuLoading")):
        L(f"call {setter} 1")
        L(f"call {getter}")
    for setter, getter in (("setSatelliteAvailability", "getSatelliteAvailability"),
                           ("setArtilleryAvailability", "getArtilleryAvailability"),
                           ("setUAVAvailability", "getUAVAvailability"),
                           ("setVehicleDropAvailability", "getVehicleDropAvailability")):
        L(f"call {setter} 1.5")
        L(f"call {getter}")
    for sel in range(5):
        L(f"call getEditData {sel}")
        L(f"call getStringData {sel}")
    L("call getMaximumNrOfCPs")
    for owner, getter in (("system", "getSystem"), ("map", "getMap"), ("builder", "getBuilder"),
                          ("question", "getQuestionManager"), ("kit", "getKitSelection"),
                          ("score", "getScoreboard"), ("voip", "getVoip"),
                          ("votemap", "getVoteMap"), ("ammo", "getAmmo"),
                          ("vehicleinfo", "getVehicleInformation"), ("squad", "getSquad"),
                          ("commander", "getCommander"), ("messages", "getMessages")):
        L(f"owner {owner} 7")
        L(f"call {getter}")
    L("owner adapter 1")
    L("call getInformationAdapter")
    for owner, token, getter in (("radio_infantry", 2, "getInfantryRadio"),
                                 ("radio_vehicle", 3, "getVehicleRadio"),
                                 ("radio_squad", 4, "getSquadRadio"),
                                 ("radio_leader", 5, "getSquadLeaderRadio"),
                                 ("radio_commander", 2, "getCommanderRadio")):
        L(f"owner {owner} {token}")
        L(f"call {getter}")
    L("field mode 4")
    L("field prev 7")
    L("owner radio_infantry 1")
    L("radio 1 0 0")
    L("call updateRadioMode")
    L("field mode 4")
    L("field prev 7")
    L("radio 1 0 1")
    L("call updateRadioMode")
    L("field mode 4")
    L("field prev 7")
    L("radio 1 1 0")
    L("call updateRadioMode")
    L("call activateRadio 1")
    L("call resetRadio 1")
    L("call unignorePlayer 99")


def script_text(seed=113, scenarios=24):
    s = Script(seed)
    for _ in range(scenarios):
        s.scenario()
    edges(s)
    return "\n".join(s.lines) + "\n"


def function_damages():
    """One break per function in the manager's Blood files: replace its body with a wrong one."""
    stubs = {"bool": "false", "i32": "0", "u32": "1u32", "f32": "0.0", "str": '""',
             "Vec<f32>": "[0.0, 0.0, 0.0, 0.0]", "Vec<str>": "[]",
             "RadioState": "RadioState { enabled: false, active: true, resets: 7u32 }",
             "Viewport": "Viewport { x: 0u32, y: 0u32, w: 0u32, h: 0u32 }"}
    out = []
    for rel in ("state.blood", "events.blood", "viewport.blood"):
        path = common.REPO / "blood/pkg/menu/manager" / rel
        lines = path.read_text().splitlines()
        i = 0
        while i < len(lines):
            m = re.match(r"(pub |priv )?fn ([A-Za-z0-9_.]+)\((.*)$", lines[i])
            if not m or "{" not in lines[i]:
                i += 1
                continue
            start = i
            depth = 0
            j = i
            opened = False
            while j < len(lines):
                for ch in lines[j]:
                    if ch == "{":
                        depth += 1
                        opened = True
                    elif ch == "}":
                        depth -= 1
                if opened and depth == 0:
                    break
                j += 1
            sig_line = lines[start]
            name = m.group(2)
            open_at = sig_line.index("{")
            sig = sig_line[:open_at].rstrip()
            original = "\n".join(lines[start:j + 1])
            ret_m = re.search(r"->\s*([A-Za-z0-9_<>, \[\]]+?)\s*$", sig)
            ret = ret_m.group(1).strip() if ret_m else None
            if name == "RadioState.new":
                repl = 'pub fn RadioState.new() -> RadioState { RadioState { enabled: false, active: false, resets: 0 } }'
            elif name == "Manager.new":
                old = "max_cps: 10,"
                if old not in original:
                    raise common.Failed(f"function_damages: {name} default line not found")
                out.append((f"pkg/menu/manager/{rel}", old, "max_cps: 11,"))
                i = j + 1
                continue
            elif name == "tick_chat_hook":
                i = j + 1
                continue
            elif ret is None:
                repl = sig + " { }"
            elif ret in stubs:
                repl = sig + " { " + stubs[ret] + " }"
            else:
                i = j + 1
                continue
            if repl != original.replace("\n", " ").strip() and repl != original:
                if original in "\n".join(lines):
                    out.append((f"pkg/menu/manager/{rel}", original, repl))
            i = j + 1
    return out


def oracle(ctx):
    program = ctx.work / "D6" / "oracle"
    program.parent.mkdir(parents=True, exist_ok=True)
    if not program.exists():
        ctx.cxx_compile(SOURCE_FILES + [str(ENGINE / s) for s in SOURCES], FLAGS, program,
                        includes=INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"])
    return program


def blood_program(ctx, name, mutations):
    program = ctx.work / "D6" / name
    ws = ctx.workspace(f"D6-{name}", mutations=mutations, programs=["check_D6"])
    ctx.blood_build(ws, "check_D6.main", program)
    return program


def run_script(ctx, program, script):
    started = time.monotonic()
    r = ctx.run([program, script], timeout=300)
    return r.stdout, time.monotonic() - started


def count_differences(a, b):
    la, lb = a.splitlines(), b.splitlines()
    n = max(len(la), len(lb))
    return sum(1 for i in range(n) if (la[i] if i < len(la) else None) != (lb[i] if i < len(lb) else None))


def check(ctx, damaged):
    out = ctx.work / "D6"
    out.mkdir(parents=True, exist_ok=True)
    script = out / "script.txt"
    script.write_text(script_text())
    cpp = oracle(ctx)
    rows = []
    if not damaged:
        blood = blood_program(ctx, "clean", [])
        cpp_text, cpp_s = run_script(ctx, cpp, script)
        blood_text, blood_s = run_script(ctx, blood, script)
        if not cpp_text:
            raise common.Failed("the C++ oracle printed nothing")
        cases = len(cpp_text.splitlines())
        diff = count_differences(cpp_text, blood_text)
        rows.append(common.Row(NAME, "functions", cases, diff, cpp_s * 1e9 / max(cases, 1),
                               blood_s * 1e9 / max(cases, 1),
                               "page mode, configuration, state, radios, token strings, events and viewport, "
                               "every field after every call"))
    else:
        small = out / "damage-script.txt"
        small.write_text(script_text(seed=349, scenarios=4))
        cpp_text, _ = run_script(ctx, cpp, small)
        damages = function_damages() + EXTRA_DAMAGES
        # One scratch workspace: each damage is applied in place, built, run, and the file restored,
        # so the Blood build cache reuses every unchanged package object between the damages.
        ws = ctx.workspace("D6-damage", programs=["check_D6"])
        mutant = out / "mutant"
        missed = []
        total = 0
        try:
            for idx, (rel, old, new) in enumerate(damages):
                file = ws / rel
                original = file.read_text()
                if original.count(old) != 1:
                    raise common.Failed(f"damage {idx} for {rel} occurs {original.count(old)} times")
                file.write_text(original.replace(old, new))
                try:
                    ctx.blood_build(ws, "check_D6.main", mutant)
                    text, _ = run_script(ctx, mutant, small)
                finally:
                    file.write_text(original)
                d = count_differences(cpp_text, text)
                total += d
                if d == 0:
                    missed.append(f"{rel}: {old[:60]}")
        finally:
            shutil.rmtree(ctx.work / "ws" / "D6-damage", ignore_errors=True)
        if missed:
            raise common.Failed(f"{len(missed)} damaged copies went unnoticed: " + "; ".join(missed))
        rows.append(common.Row(NAME, "functions", len(cpp_text.splitlines()), total, None, None,
                               f"{len(damages)} damaged copies, every function in the manager files broken, "
                               "each caught"))
    rows.append(tests.run(ctx, NAME, "pkg/menu", OWN_DAMAGE if damaged else None,
                          "the manager's own Blood tests of the page, state, tokens, events and viewport"))
    return rows
