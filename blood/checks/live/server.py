"""One round on the C++ server with the bridge's scripted test player (Code/BloodBridge/check.sh --live)."""
import shutil

import common

SECONDS = 45


def play(ctx, label, mutations=()):
    """Runs the round once per label and returns (its folder, what the check printed)."""
    out = ctx.work / f"live-{label}"
    printed = out / "check.txt"
    if printed.exists():
        return out, printed.read_text()
    server = ctx.data.parent.parent / "blood-client/server"
    if not (server / "bf2").exists():
        raise common.Failed(f"no C++ server at {server}")
    ws = ctx.workspace(f"live-{label}/blood", mutations=mutations)
    shutil.copytree(common.REPO / "Code/BloodBridge", ws.parent / "Code/BloodBridge", dirs_exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    r = ctx.run(["systemd-run", "--user", "--scope", "--quiet", "-p", "MemoryMax=8G",
                 ws.parent / "Code/BloodBridge/check.sh", "--live", server, SECONDS],
                env=dict(ctx.data_env(), BLOOD=ctx.blood, OUT=str(out)), ok=(0, 1), timeout=600)
    printed.write_text(r.stdout + r.stderr)
    return out, r.stdout + r.stderr
