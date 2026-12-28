"""Starts a program with a window: on workspace 4 without taking focus under Hyprland, directly elsewhere."""
import os
import pathlib
import shlex
import shutil
import subprocess
import time

import common


def run(ctx, label, argv, env=None, cwd=None, timeout=300):
    """Runs argv to its end and returns (exit status, what it printed). The program's processes are
    in a systemd scope named after `label`, so a run that hangs can be stopped whole."""
    folder = ctx.work / "desktop"
    folder.mkdir(parents=True, exist_ok=True)
    log, done = folder / f"{label}.log", folder / f"{label}.done"
    done.unlink(missing_ok=True)
    unit = f"parity-{label}-{os.getpid()}"
    settings = [f"{k}={v}" for k, v in (env or {}).items()]
    limited = ["systemd-run", "--user", "--scope", "--quiet", "-p", "MemoryMax=8G", f"--unit={unit}",
               "env", *settings, *[str(a) for a in argv]]
    script = (f"cd {shlex.quote(str(cwd or folder))} && {shlex.join(limited)} > {shlex.quote(str(log))} 2>&1; "
              f"echo $? > {shlex.quote(str(done))}")
    command = shlex.join(["bash", "-c", script])
    if shutil.which("hyprctl") and os.environ.get("HYPRLAND_INSTANCE_SIGNATURE"):
        lua = command.replace("\\", "\\\\").replace("'", "\\'")
        subprocess.run(["hyprctl", "eval",
                        f"hl.exec_cmd('{lua}', {{ workspace = '4 silent', no_initial_focus = true, float = true }})"],
                       check=True, capture_output=True)
    else:
        subprocess.Popen(["bash", "-c", script], start_new_session=True)
    end = time.monotonic() + timeout
    try:
        while not done.exists() or not done.read_text().strip():
            if time.monotonic() > end:
                raise common.Failed(f"{label}: still running after {timeout} s; see {log}")
            time.sleep(1)
    finally:
        if not done.exists():
            subprocess.run(["systemctl", "--user", "stop", f"{unit}.scope"], capture_output=True)
    return int(done.read_text()), pathlib.Path(log).read_text(errors="replace")
