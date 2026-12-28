"""Runs the installed C++ client on gaza_2 twice to record what a running C++ game really does.

Run 1, under gdb, records the ground height calls; both runs save the spawn screen, whose camera the
level fixes, so the two pictures show how much two C++ runs differ.
"""
import os
import shutil

import common
from live import desktop

CALLS = 20000
# The click is the briefing room's Join Game button in a 1280 by 800 window; only after it does the camera
# take the level's spawn screen view. The button is not always ready for the first click, and on the spawn
# screen the second one lands below every control. Hiding the HUD takes the spawn menu off the picture, and
# the last wait lets the bots move, so more of the game's height calls are recorded.
SCRIPT = """timeout 200
wait-log [PLAY]
wait-ms 8000
click 1100 778
wait-ms 4000
click 1100 778
wait-ms 4000
console renderer.drawHud 0
wait-ms 4000
capture spawn
wait-ms 15000
quit
end
"""


def client_home(ctx, home):
    """A copy of the installed C++ client's layout whose client program can be wrapped in gdb."""
    fake = ctx.work / "cpp-home"
    shutil.rmtree(fake, ignore_errors=True)
    bin_dir = fake / "cpp-client/bin"
    bin_dir.mkdir(parents=True)
    (fake / "game").symlink_to(home / "game")
    for name in ("lib", "cache"):
        (fake / "cpp-client" / name).symlink_to(home / "cpp-client" / name)
    shutil.copytree(home / "cpp-client/state", fake / "cpp-client/state", symlinks=True)
    for entry in (home / "cpp-client/bin").iterdir():
        if entry.name != "bf2_client":
            (bin_dir / entry.name).symlink_to(entry)
    wrapper = bin_dir / "bf2_client"
    program = home / "cpp-client/bin/bf2_client"
    gdb = common.CHECKS / "live/heights_gdb.py"
    wrapper.write_text("#!/bin/bash\n"
                       'if [ -n "$BF2_HEIGHTS_OUT" ]; then\n'
                       f'    exec gdb -batch -nx -x "{gdb}" --args "{program}" "$@"\n'
                       "fi\n"
                       f'exec "{program}" "$@"\n')
    wrapper.chmod(0o755)
    return fake


def client_run(ctx, home, fake, number, heights):
    out = ctx.work / f"client-{number}"
    shutil.rmtree(out, ignore_errors=True)
    (out / "captures").mkdir(parents=True)
    script = out / "input.txt"
    script.write_text(SCRIPT)
    env = {"OPENBF2_CPP_HOME": str(fake), "OPENBF2_CPP_LOG_DIR": str(out), "BF2_CAPTURE_DIR": str(out / "captures"),
           "BF2_INPUT_SCRIPT": str(script), "BF2_INPUT_SCRIPT_LOG": str(out / "client.log"), "BF2_PLAY_TRACE": "1"}
    if heights:
        env.update(BF2_HEIGHTS_OUT=str(heights), BF2_HEIGHTS_LIMIT=str(CALLS))
    status, _ = desktop.run(ctx, f"client-{number}", [home / "cpp-client/openbf2-cpp", "gaza", "--window"], env, timeout=500)
    pictures = list((out / "captures").glob("*spawn.png"))
    if not pictures:
        log = (out / "client.log").read_text(errors="replace") if (out / "client.log").exists() else ""
        raise common.Failed(f"the C++ client saved no picture (exit {status}): {log.strip()[-300:]}")
    return pictures[0]


def record(ctx):
    home = ctx.data.parent.parent
    if not (home / "cpp-client/openbf2-cpp").exists():
        raise common.Failed(f"no installed C++ client under {home}")
    ctx.recordings.mkdir(parents=True, exist_ok=True)
    fake = client_home(ctx, home)
    heights = ctx.recordings / "heights.bin"
    for number in (1, 2):
        picture = client_run(ctx, home, fake, number, heights if number == 1 else None)
        shutil.copy(picture, ctx.recordings / f"cpp-spawn-{number}.png")
    if not heights.exists() or not heights.stat().st_size:
        raise common.Failed("gdb recorded no height call")
