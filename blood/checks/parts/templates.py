"""The object templates: which there are, their parents and components, and the networking descriptions with their numbers.

The script lines that make templates are played by the game's own ObjectTemplateManager, template and component classes,
NetworkableInfoManager and console bindings (cpp/templates.cpp) and by pkg/game/objects/templates
(programs/check_templates). First random lines with made-up names, where both print the active template after every
line, then every such line of two maps, read from the game's archives. A case is one printed line.
"""
import concurrent.futures
import itertools
import random
import re
import sys

import common
from parts import objects, scripts, tests

NAME = "templates"
ENGINE_FILES = {
    "Core":
        "ClassFactoryInstances ClassFactoryInstantiations ClassManager ConsoleObjectBase ConsoleObjects Debug "
        "EventManager Globals ModuleRegistry OverTimeDistribution Random SettingsRepostitory StringUtil "
        "System",
    "Game/Objects":
        "AbilityHudCompTemplate CameraTemplate ControlPointTemplate DestroyableObjectTemplate EngineTemplate "
        "GenericFireArmTemplate HelpHudCompTemplate IObjectTemplate IkTemplateComponent ItemContainerTemplate "
        "ItemTemplate LandingGearTemplate MaskObjectTemplate ObjectSpawnerTemplate ObjectTemplate "
        "PerClassTemplateBodies PlayerControlObjectTemplate PostProcessCompTemplate RotationalBundleLeaves "
        "RotationalBundleTemplate SpawnPointTemplate StrategicObjectCompTemplate TemplateLeaves "
        "VehicleHudCompTemplate VehicleHudIcons WarningHudCompTemplate WeaponHudCompTemplate WindAffector",
    "Game/Objects/Base": "BundleTemplate ModuleWorldObjTemplBase SimpleObjectTemplate",
    "Game/Objects/Fx":
        "AirDraftEffectBundleTemplate DecalTemplate EffectBundleTemplate EffectProperties "
        "ModuleWorldObjTemplFx ParticleSystemTemplates ParticleTemplate SpriteParticle WheelEffectBundleTemplate",
    "Game/GameLogic/SpawnSystem": "SpawnSystemConsole",
    "Game/Objects/Game":
        "AmbientEffectArea DestroyableWindow EngineBase KitPart KitTemplate ModuleWorldObjTemplGame "
        "RotationalBundle Soldier SoldierTemplate SupplyDepot Trigger TriggerManager TriggerableManager",
    "Game/Objects/Vehicle": "ModuleWorldObjTemplVehicle",
    "Game/Objects/GameLogicComp": "AbilityGLCompTemplate ArmorGLCompTemplate RadioGLCompTemplate",
    "Game/Objects/Projectiles": "GenericProjectileTemplate",
    "Game/Objects/Projectiles/CollisionComponents": "DefaultCollisionComp ReplenishCollisionComp ResurrectCollisionComp StickyCollisionComp",
    "Game/Objects/Projectiles/DetonationComponents": "DefaultDetonationComp ReplenishDetonationComp",
    "Game/Objects/Projectiles/FollowComponents": "DefaultFollowComp PreDestinedFollowComp",
    "Game/Objects/Projectiles/PenetrateComponents": "DefaultPenetrateComp",
    "Game/Objects/Projectiles/RicochetComponents": "DefaultRicochetComp",
    "Game/Objects/Projectiles/SeekComponents": "FixedTargetComp SeekClosestTargetComp",
    "Game/Objects/Projectiles/SoundComponents": "DefaultProjectileSoundComp",
    "Game/Objects/Visual": "LightSourceTemplate",
    "Game/Objects/Weapons": "GenericFireArm",
    "Game/Objects/Weapons/AmmoComponents": "AmmoComp DefaultAmmoComp ReplenishingAmmoComp",
    "Game/Objects/Weapons/AnimationComponents": "AnimationComp DefaultAnimationComp ThrownAnimationComp",
    "Game/Objects/Weapons/DeviationComponents": "DeviationCompTemplate SimpleDeviationComp SoldierDeviationComp TargetDeviationComp",
    "Game/Objects/Weapons/FireComponents":
        "ExplosivesFireComp FireComp LPFireComp MultiFireComp SingleFireComp SpawnObjectFireComp "
        "ThrownFireComp",
    "Game/Objects/Weapons/RecoilComponents": "SoldierBasedRecoilComp WeaponBasedRecoilComp",
    "Game/Objects/Weapons/SoundComponents": "DefaultSoundComp",
    "Game/Objects/Weapons/TargetComponents": "LPTargetComp MultiFireArmTargetComp SimpleTargetComp TargetComp",
    "Game/Objects/Weapons/ZoomComponents": "DefaultZoomComp ToggleCameraComp ZoomComp",
    "Game/Utility": "Vars",
    "IO/Console": "ConsoleUtils Manager",
    "IO/Network": "INetworkable NetworkConsole NetworkableInfo",
    "Math": "Mat4 Math Vec3",
    "Scene/Object": "ObjectManagerConsole ObjectTemplateUtil",
    "Scene/Object/ObjectTypes/Base": "ObjectTemplateManager",
    "Scene/Object/ToolObject": "ModuleToolObject ObjectTemplateAdm",
    "Sound": "BfSound EngineSound EngineSoundTemplate NullSound SoldierSound SoundObjectTemplate WheelSound",
}
# (the folder of the game beside --data, its mod, map, mode and size)
MAPS = [("", "mods/pr", "gaza_2", "gpm_coop", "16"), ("bf2-demo-150", "mods/bf2", "gulf_of_oman", "sp1", "16")]
# The lines that are played. The other lines about templates set the properties of one family, whose own check plays them:
# until a family's function is in families.blood, the Blood reader refuses its lines and C++ does not.
LINES = re.compile(r"objecttemplate\.(create|active|setactive|getactive|activesafe|(set|get)?networkableinfo|createcomponent"
                   r"|deletecomponent|addtemplate|cleartemplatelist|removetemplate|setactivetemplate|setposition|setrotation)"
                   r"|networkableinfo\..*|object\.create|sound\.addsound")

# A sound that a script names again is added twice.
DAMAGE = ("pkg/game/objects/templates/reader/read.blood", "std.text.eq_ignore_ascii_case(entries[i].name, name)", "false")
# A template without a name is found.
TEST_DAMAGE = ("pkg/game/objects/templates/reader/read.blood", "    if name.is_empty() { return .None }\n", "")

NAMES = ["Crate", "crate_top", "Barrel", "winch", "Winch_arm", "raft", "lamp", "kite", "S_horn", "S_Raft_Drip", "s_horn"]
ODD_NAMES = ["", "", "", " ", "old crate", " raft", "raft ", "lamp\u00e9", "none"]
NETS = ["CrateInfo", "crateinfo", "RaftInfo", "KiteInfo"]
NUMBERS = ["0", "1", "2", "3", "-1", "1.5", "-2.25", ".5", "7e-1", "90", "180", "-45", "0.1", "360.5"]
ODD_NUMBERS = ["", "x", ".", "3e", "1e40", "-1e40", "1e-50", "+4", "- 1", "nan", "0x10", "1x", " 2", "2 ", "16777217", "255.5", "1000"]
SEPARATORS = ["/"] * 12 + [",", " ", "", "//", " / "]
COUNTS = ["0", "1", "2", "0", "1", "3", "9", "-1", "x", "", "1.7", "3000000000", " 1"]
MODES = ["PMNone", "PMLinear", "PMCubic", "PMUsePhysics", "pmlinear", "PMSoft", "", "2", " PMCubic x"]


def any_case(r, word):
    return r.choice([word, word, word.lower(), word.upper(), word.swapcase()])


def name(r):
    return r.choice(ODD_NAMES) if r.random() < 0.06 else any_case(r, r.choice(NAMES))


def number(r):
    return r.choice(ODD_NUMBERS) if r.random() < 0.12 else r.choice(NUMBERS)


def vector(r):
    parts = [number(r) for _ in range(r.choice([3, 3, 3, 3, 3, 3, 2, 1, 4]))]
    return "".join(itertools.chain.from_iterable(zip(parts, [r.choice(SEPARATORS) for _ in parts[1:]] + [r.choice(["", "", "", "/"])])))


def lines_of(r, classes, components):
    """One random line: its property and its words."""
    child = [r.choice(COUNTS)] if r.random() < 0.3 else []
    set_or_get = r.choice(["set", "set", "", "get"])
    return r.choice([
        lambda: ("objecttemplate.create", [any_case(r, r.choice(classes)), name(r)]),
        lambda: ("objecttemplate.create", [any_case(r, r.choice(["bundle", "genericfirearm", "simpleobject"])), name(r)]),
        lambda: ("objecttemplate.create", [any_case(r, r.choice(classes)), f"{r.choice(NAMES)}_{r.randrange(30)}"]),
        lambda: ("objecttemplate.create", [r.choice(["", "crate", "simple object", " bundle"]), name(r)]),
        lambda: (f"objecttemplate.{r.choice(['active', 'setactive', 'getactive'])}", [name(r)][:r.choice([1, 1, 1, 0])]),
        lambda: ("objecttemplate.activesafe", [r.choice([*classes, "crate"]), name(r)]),
        lambda: ("objecttemplate.addtemplate", [name(r)]), lambda: ("objecttemplate.addtemplate", [name(r)]),
        lambda: ("objecttemplate.addtemplate", [name(r)]), lambda: ("objecttemplate.addtemplate", [name(r)]),
        lambda: ("objecttemplate.cleartemplatelist", []) if r.random() < 0.3 else ("objecttemplate.removetemplate", child),
        lambda: ("objecttemplate.removetemplate", [r.choice(COUNTS)]),
        lambda: ("objecttemplate.setactivetemplate", [r.choice(COUNTS)]),
        lambda: ("objecttemplate.setposition", [vector(r), *child]), lambda: ("objecttemplate.setposition", [vector(r), *child]),
        lambda: ("objecttemplate.setrotation", [vector(r), *child]), lambda: ("objecttemplate.setrotation", [vector(r), *child]),
        lambda: ("objecttemplate.createcomponent", [any_case(r, r.choice([*components, "crate", ""]))]),
        lambda: ("objecttemplate.createcomponent", [any_case(r, r.choice(components))]),
        lambda: ("objecttemplate.createcomponent", [any_case(r, r.choice(components))]),
        lambda: ("objecttemplate.deletecomponent", [any_case(r, r.choice(components))]),
        lambda: (f"objecttemplate.{set_or_get}networkableinfo", [r.choice([*NETS, ""])][:r.choice([1, 1, 1, 0])]),
        lambda: ("networkableinfo.createnewinfo", [r.choice([*NETS, ""])]),
        lambda: ("networkableinfo.deleteinfo", [r.choice([*NETS, ""])]),
        lambda: ("networkableinfo.setpredictionmode", [r.choice(MODES)]),
        lambda: ("networkableinfo.setbasepriority", [number(r)]),
        lambda: ("networkableinfo.setisunique", [r.choice(["0", "1", "1", "2", "x", "", "-1", "01"])]),
        lambda: ("networkableinfo.setforcenetworkableid", [r.choice(["0", "1", "1", "2", "x", "", "-1", "01"])]),
        lambda: ("object.create", [name(r), "crate", "1"][:r.choice([1, 1, 1, 0, 2, 3])]),
        lambda: ("sound.addsound", [name(r)]),
    ])()


def script(seed, worlds, lines, classes, components):
    r = random.Random(seed)
    text = []
    for _ in range(worlds):
        text += ["world", "steps"]
        for _ in range(lines):
            what, words = lines_of(r, classes, components)
            if r.random() < 0.02:
                words = [*words, "1", "2", "3"][:r.randrange(5)]
            text.append("\t".join([what, "", *words]))
    return "\n".join(text) + "\n"


def names_in(program, table):
    """The names that the Blood program can print: the class and component names of the game."""
    return re.findall(r'"(\w+)"', re.search(rf"const {table}[^=]*= \[(.*?)\]", program, re.S)[1])


def build_engine(ctx, out):
    """The game's own classes with cpp/templates.cpp. They are many files, so two compile at a time."""
    folder = out.parent / "engine.o"
    folder.mkdir(parents=True, exist_ok=True)
    sources = [objects.ENGINE / place / f"{file}.cpp" for place, files in ENGINE_FILES.items() for file in files.split()]
    zlib = objects.ENGINE / "External/zlib-1.2.3"
    includes = [f"-I{i}" for i in (*objects.INCLUDES, zlib, zlib / "contrib/minizip")]
    sources.insert(0, common.CHECKS / "cpp/templates.cpp")

    def compile_one(source):
        made = folder / f"{source.parent.name}-{source.stem}.o"
        ctx.run(["nice", "-n", "15", ctx.cxx, *objects.FLAGS, "-O1", *includes, "-c", source, "-o", made], cwd=common.REPO)
        return made

    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        made = list(pool.map(compile_one, sources))
    # The first of two definitions is used, so what templates.cpp puts in the place of the game's own wins.
    ctx.run([ctx.cxx, "-no-pie", *made, "-Wl,--gc-sections", "-Wl,--allow-multiple-definition",
             "-Wl,--unresolved-symbols=ignore-all", "-pthread", "-o", out])


def small_names(mod, level, out):
    """Links to the files of a mod without its other maps, in small letters: extract.py asks for them that way."""
    links = {}
    for file in mod.rglob("*"):
        parts = str(file.relative_to(mod)).lower().split("/")
        if file.is_file() and (parts[0] != "levels" or parts[1:2] == [level]):
            links[out.joinpath(*parts)] = file
    if not any(link.is_relative_to(out / "levels" / level) for link in links):
        return False
    for link, file in links.items():
        link.parent.mkdir(parents=True, exist_ok=True)
        link.symlink_to(file)
    return True


def map_script(ctx, folder, home, mod, level, mode, size):
    """The lines about templates that a client reads for one map, in order; None without the game's files."""
    steps = folder / f"{level}.txt"
    if steps.exists():
        return steps
    mod = (ctx.data.parent / home if home else ctx.data) / mod
    reader, archives, files, out = (folder / name for name in ("scripts", f"{level}-mod", f"{level}-files", f"{level}-trace"))
    if not mod.is_dir() or not small_names(mod, level, archives):
        return None
    if not reader.exists():
        ctx.blood_build(ctx.workspace(f"{NAME}-scripts"), "scripts.main", reader)
    ctx.run([sys.executable, "-I", scripts.CHECK / "extract.py", archives, level, files])
    out.mkdir()
    ctx.run([reader, files, level, mode, size, out])
    trace = (out / "trace.tsv").read_bytes().split(b"\n")
    steps.write_bytes(b"world\n" + b"".join(line + b"\n" for line in trace if LINES.fullmatch(line.split(b"\t")[0].decode("latin-1"))))
    return steps


def compare(ctx, engine, port, steps, tag, kind, note):
    sides = [steps.with_name(f"{steps.stem}-{side}.out") for side in ("cpp", f"blood-{tag}")]
    seconds = [objects.play(ctx, program, [steps], out) for program, out in zip((engine, port), sides)]
    with open(sides[0], "rb") as a, open(sides[1], "rb") as b:
        pairs = [x == y for x, y in itertools.zip_longest(a, b)]
    if not any(pairs):
        raise common.Failed(f"{NAME}: nothing in {steps.name} was the same")
    return common.Row(NAME, kind, len(pairs), pairs.count(False), seconds[0] * 1e9 / len(pairs), seconds[1] * 1e9 / len(pairs), note)


def check(ctx, damaged):
    folder = ctx.work / NAME
    folder.mkdir(parents=True, exist_ok=True)
    engine, tag = folder / "engine", "damaged" if damaged else "clean"
    if not engine.exists():
        build_engine(ctx, engine)
    port = ctx.blood_build(ctx.workspace(f"{NAME}-{tag}", mutations=[DAMAGE] if damaged else [], programs=["check_templates"]),
                           "check_templates.main", folder / f"blood-{tag}")
    program = (common.CHECKS / "programs/check_templates/check_templates.blood").read_text()
    steps = folder / "random.txt"
    steps.write_text(script(46, 400, 150, names_in(program, "CLASSES"), names_in(program, "COMPONENTS")))
    rows = [compare(ctx, engine, port, steps, tag, "functions", "random lines with made-up names, the active template after each")]
    for home, *where in MAPS:
        steps = map_script(ctx, folder, home, *where)
        if steps:
            rows.append(compare(ctx, engine, port, steps, tag, where[1], "every line that makes or links a template, then all templates; no properties"))
        else:
            rows[0].note += f"; {where[1]} not compared, its files are not here"
    return [*rows, tests.run(ctx, NAME, "pkg/game", TEST_DAMAGE if damaged else None, "the part's own tests")]
