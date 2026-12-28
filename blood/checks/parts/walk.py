"""Walking: Blood's soldier against paths recorded from the C++ engine's own soldier (blood/pkg/walk/check).

The part's run.sh builds the walker and walks every scene; this counts, tick by tick, the recorded ticks on
which any of position, speed, facing, pose or ground contact differs in any bit.
"""
import importlib.util
import time

import common

NAME = "walk"
DAMAGE = ("pkg/walk/soldier.blood", "0.8, 2.0, 1.5, 3.9, 7.0", "0.8, 2.0, 1.5, 3.89, 7.0")


def check(ctx, damaged):
    ws = ctx.workspace("walk-damaged" if damaged else "walk", mutations=[DAMAGE] if damaged else [])
    out = ctx.work / ("walk-damaged-out" if damaged else "walk-out")
    theirs = ws / "pkg/walk/check"
    r = ctx.run(["sh", theirs / "run.sh"], env=dict(ctx.data_env(), WALK_WORK=str(out)), ok=(0, 1))
    if not list(out.glob("*.blood.txt")):
        raise common.Failed(f"walk: no path was walked: {(r.stderr or r.stdout).strip()[-300:]}")
    spec = importlib.util.spec_from_file_location("walk_compare", theirs / "compare.py")
    compare = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compare)

    cases = differences = ticks = 0
    seconds = 0.0
    for path in sorted((theirs / "paths").glob("*.txt")):
        engine = compare.read(path)
        blood = compare.read(out / f"{path.stem}.blood.txt")
        cases += len(engine)
        differences += sum(engine[t] != blood.get(t) for t in engine)
        scene = out / "scenes" / f"{path.stem}.scene"
        started = time.monotonic()
        ctx.run([out / "walk", "replay", scene], env=ctx.data_env())
        seconds += time.monotonic() - started
        ticks += max(blood, default=0)
    # The part's own guards (every mesh opens, half a mesh is refused, a missing wall is seen) count as one case.
    failed_guards = "walk check passed" not in r.stdout
    note = "every tenth tick of the recorded C++ paths; Blood time is per tick, loading included"
    if failed_guards and not differences:
        differences, note = 1, note + "; the part's own script failed"
    return [common.Row(NAME, "recorded paths", cases, differences, None, seconds * 1e9 / max(ticks, 1), note)]
