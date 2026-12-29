"""Receiving: reading what the server says of soldiers, kits, weapons and simple objects, and guessing between messages.

The game's own GhostManager, NetworkManager, SoldierNetworkable, SimpleObjectNetworkable and KitNetworkable
(cpp/receive.cpp) write random messages and read them again, and GameClient guesses between them. pkg/game
(programs/check_receive) reads the same messages. After every step both print the calls that were made, every record and
every field, and a case is one printed line. One scenario in five also breaks messages: wrong lengths, flipped bits and
messages cut short. Everything is made up here; no game file is read.
"""
import common
from parts import objects, tests

NAME = "receive"
SOURCES = [*objects.SOURCES,
           *(f"Game/Objects/Networkables/{f}.cpp" for f in ("SoldierNetworkable", "SimpleObjectNetworkable", "KitNetworkable")),
           "Game/Common/GhostManager.cpp", "Game/Common/ServerConnection.cpp", "Game/GameClient/GameClient.cpp",
           "Game/Objects/RotationalBundleTemplate.cpp",
           "IO/Network/NetworkableBase.cpp", "IO/Network/NetworkableInfo.cpp", "IO/BitStream.cpp", "Math/Quat.cpp", "Physics/PhysicsUtil.cpp"]

# Calls that the object core does not make yet, and a node that can be fixed. They go once pkg/game/network/state.blood
# and pkg/game/movement/state.blood have them.
HOOKS = [
    ("pkg/game/network/state.blood", "        net = (given + 1) & 0xffff\n    }\n",
     "        net = (given + 1) & 0xffff\n    }\n    game.network.ghosts.added(mut w, id)\n"),
    ("pkg/game/network/state.blood", "        if game.objects.get(w, o).net.is_none() { continue }\n",
     "        if game.objects.get(w, o).net.is_none() || !game.network.ghosts.is_sent(w, id, o) { continue }\n"),
    ("pkg/game/network/state.blood", "        let i = place_of(w, gone)\n",
     "        game.network.ghosts.removed(mut w, gone)\n        let i = place_of(w, gone)\n"),
    ("pkg/game/network/state.blood", "    if game.objects.class_of(w, id) == .PlayerControlObject { out.push(id) }",
     "    if game.network.ghosts.has_seat(w, id) { out.push(id) }"),
    ("pkg/game/network/state.blood", "if game.objects.class_of(w, o) != .PlayerControlObject {", "if !game.network.ghosts.has_seat(w, o) {"),
    ("pkg/game/movement/state.blood", """    game.check.note(mut w, "node mobile ", node)
    true
""", """    for o in w.objects.list { if o.alive && o.node == .Some(node) { return !w.objects.templates[o.template].name.ends_with("_fixed") } }
    true
"""),
]

DAMAGE = ("pkg/game/network/simple/read.blood", "r.ammo = s.take(5)", "r.ammo = s.take(4)")
TEST_DAMAGE = ("pkg/game/network/ghosts/receive.blood", "if net == TEAMS { return .Some(.Teams) }", "")


def check(ctx, damaged):
    # The compared messages are written by the C++ classes, so the C++ side makes the script.
    engine = ctx.work / NAME / "receive"
    engine.parent.mkdir(parents=True, exist_ok=True)
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / "cpp/receive.cpp", *(objects.ENGINE / s for s in SOURCES)], objects.FLAGS, engine,
                        includes=objects.INCLUDES, link=["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-pthread"])
    script = ctx.run([engine, "make", 1229, 120]).stdout
    if damaged:  # HOOKS change both copies, so `compare` gives them one name and would take the first one again
        (engine.parent / "check_receive-damaged").unlink(missing_ok=True)
    return [objects.compare(ctx, NAME, "receive", SOURCES, "check_receive", [*HOOKS, *([DAMAGE] if damaged else [])], [("play",)], script,
                            "messages about soldiers, kits, weapons and simple objects, read and guessed between"),
            tests.run(ctx, NAME, "pkg/game/network", TEST_DAMAGE if damaged else None, "the part's own tests")]
