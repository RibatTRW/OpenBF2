#!/usr/bin/env python3
"""Writes the two message files of bridge_tests.blood, next to this script.

Every name and number here is made up, so the files hold nothing of any game or of a session on a
server. They are laid out as Code/BloodBridge/README.md says, in the order a server's messages come:
the tables first, then states, with names sent before the message that uses them.
"""
import pathlib
import struct

NONE = 0xFFFF
FLAG_NAMES = [f"flag_{word}" for word in ("amber", "birch", "cedar", "dune", "ember", "fern", "grove")]
# Seven kits a side; the slot is the place in the side's list.
KIT_NAMES = [f"{side}_{role}" for side in ("red", "blue")
             for role in ("captain", "runner", "scout", "gunner", "fixer", "healer", "breaker")]
WEAPON_NAMES = ["toy_rifle", "toy_pistol"]
ROUND_NAMES = ["toy_pellet", "toy_popper"]
SOLDIER_NAMES = ["doll_blue", "doll_red_1", "doll_red_2", "doll_red_3"]
PLAYER_NAME = "Tester"

OWNERS = [1, 1, 2, 0, 1, 2, 2]


def message(kind, body):
    return struct.pack("<BB", 2, kind) + body


def names(first, texts):
    body = struct.pack("<HH", first, len(texts))
    for text in texts:
        body += struct.pack("<B", len(text)) + text.encode()
    return message(2, body)


def flags():
    body = struct.pack("<B", len(FLAG_NAMES))
    for i in range(len(FLAG_NAMES)):
        body += struct.pack("<HHfff", 100 + i, i, 16.0 * i, 8.0, -16.0 * i)
    return message(3, body)


def spawn_points():
    return message(4, struct.pack("<HHBBfff", 1, 1, 2, 6, 96.5, 8.25, -96.75))


def kits():
    body = struct.pack("<H", len(KIT_NAMES))
    for i in range(len(KIT_NAMES)):
        body += struct.pack("<BBH", 1 + i // 7, i % 7, len(FLAG_NAMES) + i)
    return message(5, body)


def own(entity, alive, health, magazine, spares, weapon, can_spawn, seconds):
    return struct.pack("<HBfHHHBf", entity, alive, health, magazine, spares, weapon, can_spawn, seconds)


def entity(ident, kind, team, state, name, position, rotation, health, outfit=(NONE, 0, NONE, 0.0, 0)):
    """A soldier's outfit is kit, kit number, weapon, aim and zoom; nothing else has one."""
    body = struct.pack("<HBBHH7f", ident, kind, team, state, name, *position, *rotation, health)
    return body + (struct.pack("<HBHfB", *outfit) if kind == 0 else b"")


def state(tick, tickets, player, entities):
    body = struct.pack("<IHHB", tick, *tickets, len(OWNERS)) + bytes(OWNERS) + player
    body += struct.pack("<H", len(entities)) + b"".join(entities)
    return message(1, body)


def event(tick, what, mine, team, victim_team, killer, victim, weapon):
    return message(6, struct.pack("<IBBBBHHH", tick, what, mine, team, victim_team, killer, victim, weapon))


def impact(tick, what, how, name, mine, other, position, normal, direction):
    return message(8, struct.pack("<IBBHHH9f", tick, what, how, name, mine, other, *position, *normal, *direction))


def own_team(team):
    return message(7, struct.pack("<B", team))


def recording(path, messages):
    out = b"BF2REC01"
    for i, data in enumerate(messages):
        out += struct.pack("<QI", 1000 * (i + 1), len(data)) + data
    path.write_bytes(out)


def main():
    here = pathlib.Path(__file__).resolve().parent
    weapons_at = len(FLAG_NAMES) + len(KIT_NAMES)
    soldiers_at = weapons_at + len(WEAPON_NAMES)
    player_at = soldiers_at + len(SOLDIER_NAMES)
    rounds_at = player_at + 1
    tables = [names(0, FLAG_NAMES), names(len(FLAG_NAMES), KIT_NAMES)]

    red_scout, blue_breaker = len(FLAG_NAMES) + 2, len(FLAG_NAMES) + 13

    # Three soldiers the test looks up by id, the last of them dead, then fourteen more of every kind,
    # some with state bits.
    entities = [
        entity(900, 0, 2, 0, soldiers_at, (64.5, 32.25, 12.75), (90.0, 0.0, 0.0), 100.0,
               (blue_breaker, 14, weapons_at, -12.5, 0)),
        entity(701, 0, 1, 10, soldiers_at + 1, (150.125, 24.5, -40.5), (-45.0, 5.0, 0.0), 80.0,
               (red_scout, 3, weapons_at + 1, 5.25, 2)),
        entity(702, 0, 1, 32, soldiers_at + 2, (-300.75, 24.5, 210.25), (180.0, -5.0, 0.0), 0.0),
    ]
    for i in range(14):
        entities.append(entity(1000 + i, i % 3, 1 + i % 2, 1 << (i % 6), soldiers_at + i % 4,
                               (-7.5 * i, 2.0 + i, 3.25 * i), (15.0 * i, 0.0, 0.0), 100.0 - i))

    recording(here / "made_up_match.bin", [
        tables[0],
        flags(),
        spawn_points(),
        tables[1],
        kits(),
        state(5, (310, 270), own(NONE, 0, 0.0, 0, 0, NONE, 1, 0.0), []),
        names(weapons_at, WEAPON_NAMES),
        names(soldiers_at, SOLDIER_NAMES),
        state(36, (310, 270), own(900, 1, 87.5, 29, 8, weapons_at, 0, 0.0), entities),
    ])
    recording(here / "made_up_round.bin", [
        tables[0],
        tables[1],
        own_team(2),
        names(weapons_at, WEAPON_NAMES),
        names(soldiers_at, SOLDIER_NAMES),
        names(player_at, [PLAYER_NAME]),
        names(rounds_at, ROUND_NAMES),
        # A pellet glances off a wall, and a popper blows up on level ground.
        impact(60, 0, 1, rounds_at, 3001, 41, (75.125, 26.5, 4.25), (-1.0, 0.0, 0.0), (0.6, 0.0, -0.8)),
        impact(75, 1, 0, rounds_at + 1, 3002, 7, (-12.5, 3.75, 80.0), (0.0, 1.0, 0.0), (0.0, -1.0, 0.0)),
        # The player gives up: he is killer and victim, and no weapon did it.
        event(90, 2, 3, 2, 2, player_at, player_at, NONE),
        # The round's time runs out and side 1 wins.
        event(1500, 3, 0, 1, 0, NONE, NONE, NONE),
    ])


if __name__ == "__main__":
    main()
