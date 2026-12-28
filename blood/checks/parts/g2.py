"""The weapon components: deviation, recoil, zoom, animation and target lock-on.

The same random scripts are played by the game's own C++ component classes (cpp/g2.cpp) and by
pkg/game/weapons (programs/check_g2), and every field is printed after every call. A case is one printed line.
The templates and numbers are made up here; no game file is read.
"""
import random

import common
from parts import objects, terrain

NAME = "g2"
ENGINE = terrain.ENGINE
FLAGS = objects.FLAGS
INCLUDES = objects.INCLUDES
SOURCES = [
    *(f"Game/Objects/{f}.cpp" for f in (
        "IObject", "IObjectComponent", "IObjectTemplate", "ObjectTemplate", "PerClassTemplateBodies", "WeaponComp",
        "GenericFireArmTemplate", "Base/SimpleObject", "Base/SimpleObjectTemplate", "Base/Bundle", "Base/BundleTemplate",
        "Game/AnimatedBundle", "Weapons/GenericFireArm",
        "Weapons/DeviationComponents/DeviationComp", "Weapons/DeviationComponents/DeviationCompTemplate",
        "Weapons/DeviationComponents/SimpleDeviationComp", "Weapons/DeviationComponents/SoldierDeviationComp",
        "Weapons/DeviationComponents/TargetDeviationComp",
        "Weapons/RecoilComponents/WeaponBasedRecoilComp", "Weapons/RecoilComponents/SoldierBasedRecoilComp",
        "Weapons/ZoomComponents/ZoomComp", "Weapons/ZoomComponents/DefaultZoomComp",
        "Weapons/ZoomComponents/ToggleCameraComp",
        "Weapons/AnimationComponents/AnimationComp", "Weapons/AnimationComponents/DefaultAnimationComp",
        "Weapons/AnimationComponents/ThrownAnimationComp",
        "Weapons/TargetComponents/TargetComp", "Weapons/TargetComponents/SimpleTargetComp",
        "Weapons/TargetComponents/MultiFireArmTargetComp", "Weapons/TargetComponents/LPTargetComp")),
    *(f"Scene/Object/{f}.cpp" for f in ("Object", "ObjectUtil", "ObjectPredicator")),
    *(f"Core/{f}.cpp" for f in ("Random", "System", "Debug", "StringUtil", "Globals")),
    "IO/Input/InputMapStream.cpp", "Game/Objects/Fx/ParticleTemplate.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp", "Game/Utility/Vars.cpp"]

# The tick conversion of the zoom delays is shortened by one.
DAMAGE = ("pkg/game/weapons/zoom/zoom.blood",
          "pub fn stored_ticks(seconds: f32) -> i32 { (seconds * 30.0).to_i32() }",
          "pub fn stored_ticks(seconds: f32) -> i32 { (seconds * 29.0).to_i32() }")

FLOATS = ["0", "0.5", "1", "-1", "2", "2.5", "0.1", "0.2", "0.3", "3.3", "7.7", "12.25", "-0.5", "30"]
INTS = ["0", "1", "2", "3", "4", "5", "8", "-1", "-2", "10"]
BOOLS = ["0", "1"]
INPUTS = ["PIFire", "PIAltFire", "PIToggleCamera", "PINone", "PIYaw", "0", "31", "63", "64", "7"]
SYSTEMS = ["TSNone", "TSWireGuided", "TSTVGuided", "TSHeatSeeking", "TSLaserGuided", "TSParabellic",
           "tswireguided", "0", "1", "2", "3", "4", "5", "6", "bogus"]
DISTS = ["CRD_NONE/1/0/0", "CRD_UNIFORM/0.5/2.5/1", "CRD_EXPONENTIAL/1.5/0.5/0", "CRD_NORMAL/3.5/0.25/1", "CRD_BOGUS/2/1/1"]
WORDS = ["gun", "rifle_gl", "targetObject", "x", "-"]

DEV_BASE = ["firedevadd", "firedevsub", "firedevmax", "mindev", "subprojectiledev", "setfiredev"]
DEV_SOLDIER = ["setturndev", "setspeeddev", "setmiscdev", "turndevaddpitch", "turndevaddyaw", "turndevsub",
               "turndevmax", "speeddevaddforward", "speeddevaddstrafe", "speeddevsub", "speeddevmax",
               "miscdevaddjump", "miscdevsub", "miscdevmax", "devmodstand", "devmodcrouch", "devmodlie", "devmodzoom"]
DEV_TARGET = ["radius"]
REC_WEAPON = ["recoilsize", "recoilspeed", "recoilspeedgb", "recoilforce", "camerarecoilspeed", "camerarecoilsize"]
REC_SOLDIER = ["hasrecoilforce", "gobackonrecoil", "recoilforceup", "recoilforceleftright", "zoommodifier",
               "recoilgraphframecount", "recoilgraphexponent", "recoilgraphtotalmovement"]
ZOOM_BASE = ["zoominput", "onlyzoomwhenprone"]
ZOOM_DEFAULT = ["addzoomfactor", "zoomdelay", "changefovdelay", "zoomlod", "zoomoutafterfire", "mousespeedmod",
                "disablemuzzlewhenzoomed"]
ZOOM_TOGGLE = ["changecameraid", "changecameraviewmode", "startcameraid", "startcameraviewmode",
               "useprojectilecamera", "allowuntoggledfire"]
ANIM_BASE = ["animateonzoom"]
ANIM_DEFAULT = ["useshiftanimation", "shiftdelay", "loopingfire"]
TARG_BASE = ["targetinput", "targetsystem", "maxdistance", "settargetatmaxdistance", "onlockchangetoweapon",
             "connectioneffect", "connectioneffectonlywhenzoomed", "usecameradirectiontotarget", "sendvehiclelockwarning"]
TARG_SIMPLE = ["usedynamicvelocity", "minvelocity", "maxvelocity", "velocitymodifier"]
TARG_MULTI = ["lockangle", "lockdelay", "loselockdelay"]
TARG_LP = ["targetobjecttemplate", "updateinterval", "disablefirewhenactivemissile", "disableguidanceonreload"]

TYPES = {}
for p in ("firedevadd", "firedevsub", "firedevmax", "mindev", "subprojectiledev"):
    TYPES[("dev", p)] = "f"
for p in ("setfiredev",):
    TYPES[("dev", p)] = "3f"
for p in ("setturndev", "setspeeddev"):
    TYPES[("dev", p)] = "4f"
TYPES[("dev", "setmiscdev")] = "3f"
for p in DEV_SOLDIER[3:] + DEV_TARGET:
    TYPES[("dev", p)] = "f"
for p in ("recoilsize", "recoilspeed", "recoilspeedgb", "recoilforce", "camerarecoilspeed", "camerarecoilsize"):
    TYPES[("rec", p)] = "f"
for p in ("hasrecoilforce", "gobackonrecoil"):
    TYPES[("rec", p)] = "b"
for p in ("recoilforceup", "recoilforceleftright"):
    TYPES[("rec", p)] = "d"
TYPES[("rec", "zoommodifier")] = "f"
TYPES[("rec", "recoilgraphframecount")] = "i"
TYPES[("rec", "recoilgraphexponent")] = "f"
TYPES[("rec", "recoilgraphtotalmovement")] = "f"
TYPES[("zoom", "zoominput")] = "in"
TYPES[("zoom", "onlyzoomwhenprone")] = "b"
TYPES[("zoom", "addzoomfactor")] = "f"
TYPES[("zoom", "zoomdelay")] = "f"
TYPES[("zoom", "changefovdelay")] = "f"
TYPES[("zoom", "zoomlod")] = "i"
TYPES[("zoom", "zoomoutafterfire")] = "b"
TYPES[("zoom", "mousespeedmod")] = "f"
TYPES[("zoom", "disablemuzzlewhenzoomed")] = "b"
for p in ("changecameraid", "changecameraviewmode", "startcameraid", "startcameraviewmode"):
    TYPES[("zoom", p)] = "i"
for p in ("useprojectilecamera", "allowuntoggledfire"):
    TYPES[("zoom", p)] = "b"
TYPES[("anim", "animateonzoom")] = "b"
TYPES[("anim", "useshiftanimation")] = "b"
TYPES[("anim", "shiftdelay")] = "f"
TYPES[("anim", "loopingfire")] = "f"
TYPES[("targ", "targetinput")] = "in"
TYPES[("targ", "targetsystem")] = "sys"
TYPES[("targ", "maxdistance")] = "f"
TYPES[("targ", "settargetatmaxdistance")] = "b"
TYPES[("targ", "onlockchangetoweapon")] = "bm"
TYPES[("targ", "connectioneffect")] = "w"
TYPES[("targ", "connectioneffectonlywhenzoomed")] = "b"
TYPES[("targ", "usecameradirectiontotarget")] = "b"
TYPES[("targ", "sendvehiclelockwarning")] = "b"
for p in ("usedynamicvelocity",):
    TYPES[("targ", p)] = "b"
for p in ("minvelocity", "maxvelocity", "velocitymodifier", "lockangle", "lockdelay", "loselockdelay", "updateinterval"):
    TYPES[("targ", p)] = "f"
for p in ("targetobjecttemplate",):
    TYPES[("targ", p)] = "w"
for p in ("disablefirewhenactivemissile", "disableguidanceonreload"):
    TYPES[("targ", p)] = "b"


def value(r, t):
    if t == "f": return r.choice(FLOATS)
    if t == "i": return r.choice(INTS)
    if t == "b": return r.choice(BOOLS)
    if t == "in": return r.choice(INPUTS)
    if t == "sys": return r.choice(SYSTEMS)
    if t == "d": return r.choice(DISTS)
    if t == "w": return r.choice(WORDS)
    if t == "bm": return r.choice(BOOLS) + " " + r.choice(WORDS)
    if t == "3f": return " ".join(r.choice(FLOATS) for _ in range(3))
    if t == "4f": return " ".join(r.choice(FLOATS) for _ in range(4))
    raise ValueError(t)


def props_for(r, fam, kind):
    if fam == "dev":
        names = ["deviation." + p for p in DEV_BASE]
        if kind == 2: names += ["deviation." + p for p in DEV_SOLDIER]
        if kind == 3: names += ["deviation." + p for p in DEV_TARGET]
        return names
    if fam == "rec":
        names = ["recoil." + p for p in (REC_WEAPON if kind == 0 else REC_SOLDIER)]
        return names
    if fam == "zoom":
        names = ["zoom." + p for p in ZOOM_BASE]
        names += ["zoom." + p for p in (ZOOM_DEFAULT if kind == 0 else ZOOM_TOGGLE)]
        return names
    if fam == "anim":
        names = ["animation." + p for p in ANIM_BASE]
        if kind == 0: names += ["animation." + p for p in ANIM_DEFAULT]
        return names
    names = ["target." + p for p in TARG_BASE]
    if kind == 1: names += ["target." + p for p in TARG_SIMPLE]
    if kind == 2: names += ["target." + p for p in TARG_MULTI]
    if kind == 3: names += ["target." + p for p in TARG_LP]
    return names


def split_prop(prop):
    fam, short = prop.split(".", 1)
    return fam, short


def set_line(r, fam, idx, property_name, allow_wrong=True):
    p = property_name.split(".", 1)[1]
    if fam == "rec" and p == "recoilgraphframecount":
        return f"{fam} set {idx} {property_name} {r.choice(['1', '2', '3', '4', '5', '8', '10'])}"
    t = TYPES[(fam, p)]
    return f"{fam} set {idx} {property_name} {value(r, t)}"


def build_scenario(r, lines):
    lines.append("new")
    dev = []
    rec = []
    zoom = []
    anim = []
    targ = []
    # Templates for each family.
    for kind in [r.choice([1, 2, 3]) for _ in range(r.randint(1, 3))]:
        dev.append(kind)
        lines.append(f"dev tpl {kind}")
    for kind in [r.choice([0, 1]) for _ in range(r.randint(1, 2))]:
        rec.append(kind)
        lines.append(f"rec tpl {kind}")
    for kind in [r.choice([0, 1]) for _ in range(r.randint(1, 2))]:
        zoom.append(kind)
        lines.append(f"zoom tpl {kind}")
    for kind in [r.choice([0, 1]) for _ in range(r.randint(1, 2))]:
        anim.append(kind)
        lines.append(f"anim tpl {kind}")
    for kind in [r.choice([1, 2, 3]) for _ in range(r.randint(1, 3))]:
        targ.append(kind)
        lines.append(f"targ tpl {kind}")
    all_tpls = [("dev", dev), ("rec", rec), ("zoom", zoom), ("anim", anim), ("targ", targ)]
    # Properties on each template, plus occasionally a property of another kind.
    for fam, kinds in all_tpls:
        for i, kind in enumerate(kinds):
            names = props_for(r, fam, kind)
            for _ in range(r.randint(3, 8)):
                p = r.choice(names)
                if r.random() < 0.12:
                    p = r.choice(sum((props_for(r, fam, k) for k in ({1, 2, 3} if fam == "dev" else ({0, 1} if fam in ("rec", "zoom", "anim") else {1, 2, 3}))), []))
                lines.append(set_line(r, fam, i, p))
    # Recoil graphs are rebuilt when the script has set the template.
    for i, kind in enumerate(rec):
        if r.random() < 0.8:
            lines.append(f"rec build {i}")
    # Components.
    dcomp = []
    for ti, kind in enumerate(dev):
        if kind != 0 and r.random() < 0.8:
            dcomp.append((kind, ti))
            lines.append(f"dev new {kind} {ti}")
    rcomp = []
    for ti, kind in enumerate(rec):
        if r.random() < 0.85:
            rcomp.append((kind, ti))
            lines.append(f"rec new {kind} {ti}")
    zcomp = []
    for ti, kind in enumerate(zoom):
        if r.random() < 0.85:
            zcomp.append((kind, ti))
            lines.append(f"zoom new {kind} {ti}")
    acomp = []
    for ti, kind in enumerate(anim):
        if r.random() < 0.85:
            acomp.append((kind, ti))
            lines.append(f"anim new {kind} {ti}")
    tcomp = []
    for ti, kind in enumerate(targ):
        if r.random() < 0.85:
            ckind = kind  # 0 base TargetComp, 1 Simple, 2 Multi, 3 LP
            if r.random() < 0.3:
                ckind = 0
            tcomp.append((ckind, ti))
            lines.append(f"targ new {ckind} {ti}")
    tick = 0
    choices = []
    for family, comps, _ in (("dev", dcomp, None), ("rec", rcomp, None), ("zoom", zcomp, None), ("anim", acomp, None), ("targ", tcomp, None)):
        for ci, (kind, ti) in enumerate(comps):
            choices.append((family, ci, kind))
    for _ in range(r.randint(12, 26)):
        if r.random() < 0.35:
            tick = r.choice([0, 1, 5, 14, 15, 16, 29, 30, 31, 60, 100, 1000, 2000])
            lines.append(f"tick {tick}")
        family, ci, kind = r.choice(choices)
        if family == "dev":
            op = r.choice(["ai", "get", "update", "zoom", "disable", "reset", "fixed"]) if kind != 1 else r.choice(["ai", "get", "update", "get"])
            if op == "ai": lines.append(f"dev call {ci} ai {r.choice(FLOATS)}")
            elif op == "update" and kind == 1: lines.append(f"dev call {ci} update {r.choice(BOOLS)}")
            elif op == "zoom" and kind == 2: lines.append(f"dev call {ci} zoom {r.choice(INTS)}")
            elif op == "disable" and kind == 2: lines.append(f"dev call {ci} disable")
            elif op == "reset" and kind == 2: lines.append(f"dev call {ci} reset")
            elif op == "fixed" and kind == 3:
                lines.append(f"dev call {ci} fixed {r.choice(INTS)} {r.choice(FLOATS)} {r.choice(FLOATS)} {r.choice(FLOATS)}")
            else: lines.append(f"dev call {ci} get")
        elif family == "rec":
            op = r.choice(["get", "get", "zoom", "reset", "disable"]) if kind == 1 else "get"
            if op == "zoom": lines.append(f"rec call {ci} zoom {r.choice(INTS)}")
            else: lines.append(f"rec call {ci} {op}")
        elif family == "zoom":
            ops = ["busy", "signal", "mouse", "factor", "cameranr", "firecomplete", "reload", "reset", "toggle", "alloweffects"] if kind == 0 else \
                  ["reset", "prev", "cameranr", "changeid", "fireallowed", "seek"]
            op = r.choice(ops)
            if op == "busy": lines.append(f"zoom call {ci} busy {tick}")
            elif op == "factor": lines.append(f"zoom call {ci} factor {r.choice([0, 1, 2, 3, 8])}")
            elif op == "reload": lines.append(f"zoom call {ci} reload {tick}")
            elif op == "toggle": lines.append(f"zoom call {ci} toggle {r.choice([7, 6, 7, 3])} {tick}")
            else: lines.append(f"zoom call {ci} {op}")
        elif family == "anim":
            ops = ["requestfire", "signal", "busy", "ammo", "disable", "firecomplete", "update", "postfire"] if kind == 0 else ["signal", "enable", "disable"]
            op = r.choice(ops)
            if op == "requestfire": lines.append(f"anim call {ci} requestfire {r.choice(BOOLS)} {r.choice(BOOLS)}")
            elif op == "ammo": lines.append(f"anim call {ci} ammo {r.choice(['-1', '0', '1', '5', '30'])}")
            elif op == "update": lines.append(f"anim call {ci} update {tick} {r.choice(BOOLS)}")
            else: lines.append(f"anim call {ci} {op}")
        else:
            ops = ["zoom", "state", "seek", "fire", "clear", "reload", "enable", "disable", "get"]
            if kind != 3: ops.append("init")
            op = r.choice(ops)
            if op == "zoom": lines.append(f"targ call {ci} zoom {r.choice(INTS)}")
            elif op == "state": lines.append(f"targ call {ci} state {r.choice(['0', '1', '2', '3'])}")
            elif op == "seek": lines.append(f"targ call {ci} seek {r.choice(BOOLS)}")
            elif op == "fire": lines.append(f"targ call {ci} fire {r.choice(BOOLS)} {r.choice(BOOLS)}")
            elif op == "clear": lines.append(f"targ call {ci} clear {r.choice(BOOLS)}")
            else: lines.append(f"targ call {ci} {op}")


def script(seed, scenarios):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        build_scenario(r, lines)
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "g2", SOURCES, "check_g2", [DAMAGE] if damaged else [], [()],
                            script(2031, 45),
                            "deviation, recoil, zoom, animation and lock-on components: made-up templates and calls, every field after every call")]
