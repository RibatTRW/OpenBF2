"""Players, squads and scores: what the server's updates and events change, and what the client asks of the server.

The same random scripts are played by the game's own Player, PlayerManager, ScoreManager, squad classes and events about players
(cpp/players.cpp) and by pkg/game (programs/check_players). After every step both print the calls that were made and
each player and squad that changed, with every field; a case is one printed line. The scripts, names and values are made
up here; no game file is read.
"""
import dataclasses
import random

import common
from parts import objects, tests

NAME = "players"
ENGINE = objects.ENGINE
SOURCES = [
    "Game/GameLogic/Player.cpp", "Game/GameLogic/ActionBuffer.cpp", "Game/Common/PlayerAction.cpp", "IO/Input/PlayerInput.cpp", "Game/Common/GameEvent.cpp", "Game/Objects/IPlayer.cpp",
    "Scene/Object/PlayerManager.cpp", "Scene/Object/PlayerScoreData.cpp", "Game/GameLogic/ScoreSystem/ScoreManager.cpp", "Game/GameLogic/ScoreSystem/TeamScore.cpp", "IO/Network/NetworkableBase.cpp",
    *(f"Game/GameLogic/SquadManager/{f}.cpp" for f in ("ClientSquadManager", "SquadManager", "Squad", "Team", "CommanderManager")),
    *(f"Game/GameEvents/{f}Event.cpp" for f in (
        "ChangePlayerName", "ChangeSquadName", "Commander", "CreatePlayer", "DestroyPlayer", "FixPlayerTeam", "Invite", "IssueSquadOrder",
        "JoinSquad", "LeaveSquad", "Medal", "Rank", "SetAcceptOrder", "SetPrivateSquad", "SetNightVision", "SetSquadLeader", "Unlock", "VerifyPlayerTeam",
        "VoipOnOff", "VoipPlayerMute")),
    *(f"Core/{f}.cpp" for f in ("System", "Debug", "StringUtil", "SettingsRepostitory", "Globals")),
    "IO/BitStream.cpp", "IO/Network/NetworkStats.cpp", "IO/Network/NetworkManager.cpp", "IO/Network/INetworkable.cpp", "Math/Mat4.cpp", "Math/Vec3.cpp"]
LINK = ["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all", "-Wl,--allow-multiple-definition", "-pthread"]

# A new leader does not join the squad.
DAMAGE = ("pkg/game/rules/players/squads/state.blood", "game.rules.players.set_squad(mut w, id, squad & 255)", "")
# Tickets have no upper limit.
TEAM_DAMAGE = ("pkg/game/rules/players/teams/state.blood", "else if tickets > 9999 { 9999 }", "")
# The points for team work are the kills.
TEST_DAMAGE = ("pkg/game/rules/players/update.blood", "score.team_work = u.team_work", "score.team_work = u.kills")

PEOPLE = ["Anna", "Bo", "Cleo", "Dag", "Eli", "Finn", "Gus", "Hedda", "Ivo", "Juno", "Kai", "Lena", "Milo", "Nora"]
SQUADS = ["Heron", "Otter", "Lynx", "Wren", "Pike", "x"]
bits = objects.bits


class Message:
    """Bits as the C++ BitStream writes them: the lowest first."""

    def __init__(self):
        self.value = self.size = 0

    def put(self, value, size):
        self.value |= (value & (1 << size) - 1) << self.size
        self.size += size

    def hex(self, end=None):
        return self.value.to_bytes((self.size + 7) // 8, "little")[:end].hex()


def update(r, mask, team):
    """An update that a server could send: `mask` says which values follow."""
    m = Message()
    m.put(mask, 28)

    def some(name, *fields):
        if mask & name:
            for most, size in fields:
                m.put(r.randint(0, most) if r.random() < 0.8 else most, size)

    some(0x1, (1, 1))
    some(0x2, (255, 9))
    some(0x8, (1, 1), (2047, 11), (2047, 12), (2047, 12), (1, 1), (2047, 11), (2047, 12))
    some(0x200000, (1, 1))
    some(0x10, (1, 1))
    some(0x2000000, (3, 2))
    for trigger in (0x40, 0x80, 0x20000):
        if mask & (trigger | 0x10000):
            on, hot = r.randint(0, 1), r.randint(0, 1)
            m.put(on, 1)
            if on or mask & 0x10000:
                for most, size in ((64, 7), (3, 2), (1, 1)):
                    m.put(r.randint(0, most), size)
                m.put(hot, 1)
                m.put(r.randint(0, 255), 8 if hot else 6)
                m.put(r.randint(0, 15), 4)
    some(0x40000, (1, 1), (1, 1))
    some(0x100, (1023, 11))
    some(0x20, (90000, 32), (1, 1))
    if mask & 0x200:
        m.put(team + 1, 3)
    some(0x400, (8, 4), (1, 1))
    some(0x800, (255, 9))
    some(0x1000, (255, 9))
    some(0x2000, (9, 5))
    some(0x4000, (31, 6), (255, 9), (255, 9), (255, 9))
    some(0x8000, (1, 1))
    some(0x400000, (1, 1))
    some(0x800000, (255, 8))
    some(0x1000000, (14, 17))
    m.put(r.randint(0, 1), 1)
    if mask & 0x4000000:
        on = r.randint(0, 1)
        m.put(on, 1)
        if on:
            m.put(r.getrandbits(29), 29)
    m.put(int(r.random() < 0.9), 1)
    some(0x8000000, (3, 3))
    # Some messages end too early. Then the team reads as none, which has no kits.
    return m.hex(r.randint(4, 12) if not mask & 0x1000 and r.random() < 0.05 else None)


class Script:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.lines = []
        self.net = 0

    def player(self):
        """Mostly somebody who is there."""
        return self.r.choice(self.there) if self.there and self.r.random() < 0.95 else self.r.randint(0, 12)

    def order(self, giver):
        """The kinds from 4 on are orders proper; a request knows only the first four."""
        r = self.r
        points = " ".join(bits(r.choice([0.0, 1.5, r.uniform(-900, 900)])) for _ in range(9))
        return f"{r.randint(0, 3 if giver == 2 else 9)} {r.choice([0, r.randint(1, 9000)])} {r.randint(0, 1)} {points}"

    def created(self):
        r = self.r
        free = [n for n in range(1, 13) if n not in self.there]
        if not free:
            return self.gone()
        n = r.choice(free)
        self.there.append(n)
        self.net += 1
        local = not self.local and r.random() < 0.7
        if local:
            self.local = n
        return f"created {n} {PEOPLE[n]} {r.randint(0, 2)} {0 if local else r.randint(0, 1)} {int(not local)} {self.net}"

    def gone(self):
        n = self.player()
        if n in self.there:
            self.there.remove(n)
        return f"gone {n}"

    def update(self):
        r = self.r
        mask = r.choice([0, 1 << r.randrange(28), 1 << r.randrange(28) | 1 << r.randrange(28), r.getrandbits(28) & r.getrandbits(28), r.getrandbits(28), 0xFFFFFFF])
        team = r.randint(-1, 2)
        if mask & 0x1000:  # a kit is only sent to a player of a team
            mask, team = mask | 0x200, max(team, 0)
        return f"update {self.player()} {int(r.random() < 0.1)} {update(r, mask & ~4, team)}"

    def set(self):
        r = self.r
        what = r.choice(["team", "team", "squad", "squad", "leader", "commander", "living", "down", "medic", "connected", "flagarea", "free",
                         "over", "over", "down-view", "down-view", "above", "fire", "mask", "talk", "talk", "mute", "voice", "forget"])
        most = {"team": 2, "squad": 9, "mask": 2}.get(what, 1)
        value = r.randint(-1 if what == "team" else 0, most)
        return f"set {self.player()} {what} {value}" + (f" {r.randint(0, 1)}" if what == "team" else "")

    def step(self):
        r = self.r
        p, team, squad, yes, kind, giver = self.player(), r.randint(1, 2), r.randint(0, 9), r.randint(0, 1), r.randint(0, 3), r.randint(0, 2)
        if r.random() < 0.6:
            squad = r.randint(1, 2)
        name = r.choice(SQUADS)
        return r.choice([
            self.time, self.time, self.time, self.tick, self.tick, self.tick, self.tick, self.update, self.update, self.update, self.update, self.update,
            self.update, self.update, self.set, self.set, self.set, self.set, self.set, self.set, self.created, self.gone, self.checks, self.messages, self.leaders, self.marks,
            lambda: f"renamed {p} {r.choice(PEOPLE)}{r.choice(['', '_2'])}",
            lambda: f"teamfix {p} {r.randint(0, 2)} {self.player()} {r.randint(0, 2)}",
            lambda: f"named {team} {squad} {name}", lambda: f"private {team} {squad} {yes}", lambda: f"leader {team} {squad} {r.choice([p, p, 255])}",
            lambda: f"accepted {team} {squad} {yes} {giver} {kind}", lambda: f"accepted {team} {squad} {yes} {giver} {kind}",
            lambda: f"order {team} {squad} {giver} {self.order(giver)}", lambda: f"order {team} {squad} {giver} {self.order(giver)}",
            lambda: f"commander {team} {r.choice([p, p, -1])}", lambda: f"rank {p} {r.randint(0, 21)}",
            lambda: f"unlocks {p} {' '.join(str(r.randint(0, 2)) for _ in range(14))}", lambda: f"medal {p} {r.randint(1, 99)} {r.randint(0, 3)}",
            lambda: f"muted {p} {self.player()} {yes}", lambda: f"voice {p} {yes}", lambda: "squads-reset" if yes and giver else self.tick(),
            lambda: f"ask-join {team} {squad} {p}", lambda: f"ask-leave {team} {squad} {p} {yes}", lambda: f"ask-invite {team} {squad} {p} {yes}",
            lambda: f"ask-leader {team} {squad} {p}", lambda: f"ask-private {team} {squad} {yes}", lambda: f"ask-name {team} {squad} {p} {name}",
            lambda: f"ask-accept {team} {squad} {yes} {giver} {kind}", lambda: f"ask-order {team} {squad} {giver} {self.order(giver)}",
            lambda: f"{r.choice(['ask-post', 'ask-nopost', 'ask-apply'])} {team} {p}", lambda: f"{r.choice(['ask-resign', 'ask-soldier', 'ask-above'])} {team}",
            lambda: f"ask-close {team} {yes}", lambda: f"who-leads {team} {squad}", lambda: f"who-commands {team}",
            lambda: f"has-accepted {team} {squad} {giver} {kind}", lambda: f"request {team} {squad} {kind}",
            lambda: f"score {p} {r.randint(-9, 99)} {r.randint(0, 9)}", lambda: f"round {p}", lambda: f"ask {p}", lambda: f"ask {p}",
            lambda: f"unlocked {p} {r.randint(0, 15)} {r.randint(0, 2)}", lambda: f"spam {p} {yes}", lambda: f"spam {p} 1", lambda: f"reloads {p}", lambda: f"fires {p}", lambda: f"fires {p}",
            lambda: f"choose {p} {r.randint(0, 15)} {r.randint(0, 2)} {r.randint(0, 15)}", lambda: f"level {yes}", lambda: f"night {yes}", lambda: f"demo {int(r.random() < 0.3)}",
            lambda: f"radio {r.randint(1, 6)} {r.randint(1, 9)} {r.randint(1, 40)}"])()

    def checks(self):
        """The server is asked about a changed team three times and no more."""
        p, team = self.player(), self.r.randint(1, 2)
        return "\n".join(f"set {p} team {(team + i) % 2 + 1} 1\n{self.tick()}" for i in range(5))

    def messages(self):
        """More radio messages than allowed, and a while later."""
        r = self.r
        p = self.player()
        lines = [f"set {p} commander {r.randint(0, 1)}", f"radio {r.randint(1, 3)} {r.randint(1, 9)} {r.choice([10, 20, 60])}"]
        lines += [f"spam {p} 1"] * r.randint(1, 8) + [line for _ in range(3) for line in (self.time(), self.tick())]
        return "\n".join(lines)

    def leaders(self):
        """Several leaders in one squad, as between two updates: the one with the best score counts."""
        r, team, squad = self.r, self.r.randint(1, 2), self.r.randint(1, 9)
        lines = []
        for _ in range(3):
            p = self.player()
            lines += [f"set {p} team {team} 0", f"set {p} squad {squad}", f"set {p} leader 1", f"score {p} {r.randint(0, 9)} 0"]
        return "\n".join([*lines, f"who-leads {team} {squad}"])

    def marks(self):
        """The local player changes team only. The old mark stays until something marks orders again, which a
        commander's order does for a leader alone."""
        r, p, team, squad = self.r, self.local or self.player(), self.r.randint(1, 2), self.r.randint(1, 9)
        return "\n".join([f"set {p} team {team} 0", f"set {p} squad {squad}", f"set {p} leader {r.randint(0, 1)}",
                          f"order {team} {squad} 0 {self.order(0)}", f"set {p} team {3 - team} 0",
                          f"order {3 - team} {squad} 1 {self.order(1)}"])

    def time(self):
        r = self.r
        passed = r.choice([33, 33, 200, 1000, 5000, 11000, r.randint(1, 40000)])
        self.ticks += max(1, passed * 30 // 1000)
        self.passed += passed
        return f"time {self.ticks} {self.passed} {self.passed + 700}"

    def tick(self):
        r = self.r
        return f"tick {bits(r.choice([1 / 30, 1 / 30, 0.1, 1.0, 7.5]))} {int(r.random() < 0.8)}"

    def scenario(self, steps):
        r = self.r
        self.there, self.local, self.ticks, self.passed = [], 0, 0, 0
        self.lines += ["new", self.time(), f"level {int(r.random() < 0.8)}", f"night {int(r.random() < 0.7)}"]
        self.lines += [self.created() for _ in range(r.randint(2, 7))]
        self.lines += [self.step() for _ in range(steps)]


def script(seed, scenarios, steps):
    s = Script(seed)
    for _ in range(scenarios):
        s.scenario(steps)
    return "\n".join(s.lines) + "\n"


def team_update(r):
    """An update of the teams' scores, with the values in the order in which ScoreManager reads them."""
    mask = r.choice([0, 1 << r.randrange(32), 1 << r.randrange(32) | 0x400400, r.getrandbits(32) & r.getrandbits(32), r.getrandbits(32), 0xFFFFFFFF])
    m = Message()
    m.put(mask, 32)

    def number(values=(0, 1, 2, 9999, 10000, 131071)):
        m.put(int(r.random() < 0.2), 1)
        m.put(r.choice([*values, r.randint(0, 12000)]), 17)

    for team in range(2):
        low, high = mask >> 12 * team, mask >> 24 + team
        for bit, times in ((low & 1, 1), (low & 2, 1), (high & 1, 2), (high & 4, 1), (high & 16, 1), (low & 4, 1), (low & 8, 1), (low & 16, 2),
                           *((low & 1 << i, 1) for i in range(5, 10))):
            for _ in range(times if bit else 0):
                number()
        if low & 0x400:
            number()
            m.put(r.randint(0, 1), 1)
            number((0, 0, 0, 1, 2))
        if low & 0x800:
            number()
    if mask & 1 << 30:
        m.put(r.randint(0, 7), 3)
    if mask & 1 << 31:
        m.put(r.randint(0, 7), 3)
        number()
        number()
    return m.hex(r.randint(1, 30) if r.random() < 0.1 else None)


def team_script(seed, scenarios, steps):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        lines.append("new")
        for _ in range(steps):
            lines.append(f"result {r.randint(-1, 300)} {r.randint(-1, 300)}" if r.random() < 0.1 else f"scores {int(r.random() < 0.1)} {team_update(r)}")
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    damage = [DAMAGE, TEAM_DAMAGE] if damaged else []
    engine = ctx.work / NAME / "players"
    if not engine.exists():
        engine.parent.mkdir(parents=True, exist_ok=True)
        ctx.cxx_compile([common.CHECKS / "cpp/players.cpp", *(ENGINE / s for s in SOURCES)], objects.FLAGS, engine, includes=objects.INCLUDES, link=LINK)
    teams = objects.compare(ctx, NAME, "players", SOURCES, "check_players", damage, [()], team_script(5903, 200, 60),
                            "tickets, bleeding, rounds won and who won, from the server's updates")
    return [objects.compare(ctx, NAME, "players", SOURCES, "check_players", damage, [()], script(5903, 400, 120),
                            "updates and events of the server, squads and orders, what the client asks, voice, score, unlocks and spam"),
            dataclasses.replace(teams, kind="team scores"),
            tests.run(ctx, NAME, "pkg/game", TEST_DAMAGE if damaged else None, "the tests of players and squads")]
