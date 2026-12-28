"""The window package has no C++ counterpart: its own check of a drawn frame's pixels."""
import re

import common
from live import desktop

NAME = "window"


def check(ctx, damaged):
    if not ctx.live:
        return [common.Row(NAME, "own check", note="opens a window; run with --live")]
    ws = ctx.workspace("window")
    program = ws / "window-check"
    ctx.blood_build(ws, "window_check.main", program)
    out = ctx.work / "window-out"
    out.mkdir(parents=True, exist_ok=True)
    # The check program damages what it draws when asked, so no source copy is needed.
    extra = ["--damage", "colour"] if damaged else []
    _, printed = desktop.run(ctx, "window-damaged" if damaged else "window", [program, "--check", "--out", out, *extra])
    found = re.search(r"check: (\d+) of (\d+) pixels right", printed)
    if not found:
        raise common.Failed(f"the window check did not finish: {printed.strip()[-300:]}")
    right, total = (int(v) for v in found.groups())
    return [common.Row(NAME, "own check", total, total - right, note="pixels worked out from what it draws")]
