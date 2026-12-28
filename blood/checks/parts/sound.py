"""Sound has no C++ counterpart to compare sample for sample: the part's own loopback check, on real game files."""
import re
import time

import common

NAME = "sound"
DAMAGE = ("pkg/sound/sound.blood", "Al.source_f(src, AL_ROLLOFF_FACTOR, 1.0)",
          "Al.source_f(src, AL_ROLLOFF_FACTOR, 0.0)")


def check(ctx, damaged):
    ws = ctx.workspace("sound-damaged" if damaged else "sound", mutations=[DAMAGE] if damaged else [])
    program = ws / "sound"
    ctx.blood_build(ws, "sound_check.main", program)
    # The check writes damaged test files under the data root, so it gets a root of its own.
    root = ctx.work / "sound-root"
    wanted = sorted(set(re.findall(r'"((?:objects|common)/[^"$]+\.(?:wav|ogg))"',
                                   (ws / "pkg/sound/sound.blood").read_text(), re.IGNORECASE)))
    missing = common.unpack(common.mounted_files(ctx.data), wanted, root)
    started = time.monotonic()
    r = ctx.run([program, root], env=ctx.data_env(), ok=(0, 1))
    seconds = time.monotonic() - started
    results = re.findall(r"RESULT passed=(\d+) failed=(\d+)", r.stdout)
    if not results:
        raise common.Failed(f"sound: the check did not finish: {r.stdout.strip()[-300:]}")
    passed, failed = (int(v) for v in results[-1])
    note = f"its own loopback check, no C++ counterpart; {len(wanted)} files named by the code"
    if missing:
        note += f", {len(missing)} not in the game archives"
    return [common.Row(NAME, "own check", passed + failed, failed, None, seconds * 1e9 / (passed + failed), note)]
