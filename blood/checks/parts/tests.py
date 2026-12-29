"""Runs a part's own Blood tests in a scratch workspace and reads the runner's last line."""
import re
import time

import common


def run(ctx, name, package, damage, note, data=False, kind="own tests", extra=None, programs=()):
    ws = ctx.workspace(f"{name}-damaged" if damage else name, mutations=[damage] if damage else [], programs=programs)
    env = dict(ctx.data_env(), **(extra or {}))
    if not data:
        env.pop("BF2_BLOOD_DATA", None)
    started = time.monotonic()
    r = ctx.run([ctx.blood, "test", package], cwd=ws, env=env, ok=(0, 1))
    seconds = time.monotonic() - started
    totals = re.findall(r"passed=(\d+) failed=(\d+) skipped=(\d+)", r.stdout + r.stderr)
    if not totals:
        raise common.Failed(f"{name}: the tests did not run: {(r.stderr or r.stdout).strip()[-300:]}")
    passed, failed, skipped = (int(v) for v in totals[-1])
    if passed + failed == 0:
        raise common.Failed(f"{name}: no test ran")
    if skipped:
        note += f"; {skipped} tests skipped for want of game data"
    return common.Row(name, kind, passed + failed, failed, None, seconds * 1e9 / (passed + failed), note)
