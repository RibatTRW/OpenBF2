"""The whole game, tick by tick. Blood has no game logic beyond walking yet, so only the C++ baseline is measured:
two rounds on the same map with the same scripted player, compared at every tick both of them reached.
"""
import collections

import common
from live import server

NAME = "game"


def ticks(ctx, program, folder):
    said = collections.defaultdict(lambda: collections.defaultdict(list))
    for line in ctx.run([program, folder / "session.bin"]).stdout.splitlines():
        kind, tick, *rest = line.split()
        said[int(tick)][kind].append(tuple(rest))
    return {t: {k: sorted(v) for k, v in facts.items()} for t, facts in said.items()}


def check(ctx, damaged):
    port = common.Row(NAME, "Blood against C++", note="Blood has no game logic beyond walking, so nothing to compare")
    if not ctx.live:
        return [common.Row(NAME, "two C++ runs", note="needs a running C++ server; run with --live"), port]
    first, _ = server.play(ctx, "first")
    second, _ = server.play(ctx, "second")
    ws = ctx.workspace("dump", programs=["dump_session"])
    program = ws / "dump"
    ctx.blood_build(ws, "dump_session.main", program)
    one, two = ticks(ctx, program, first), ticks(ctx, program, second)
    both = sorted(set(one) & set(two))
    if not both:
        raise common.Failed("the two rounds share no tick")
    counts = {name: sum(one[t].get(kind) != two[t].get(kind) for t in both)
              for name, kind in (("tickets", "T"), ("the player's health", "P"), ("soldiers or vehicles", "E"),
                                 ("events", "V"))}
    unequal = sum(one[t] != two[t] for t in both)
    note = f"of {len(both)} ticks, {unequal} differ between the two runs; " + ", ".join(
        f"{name} on {n}" for name, n in counts.items()) + "; the server seeds itself from the clock"
    return [common.Row(NAME, "two C++ runs", len(both), unequal, note=note, baseline=True), port]
