#!/usr/bin/env python3
"""[TEMP] Which compiled shaders each game finds after tools/linux/openbf2-cpp starts it.

Runs the real command with a stand-in client; no game files, graphics card or window."""
import os
from pathlib import Path
import subprocess
import tempfile

LAUNCHER = Path(__file__).resolve().parents[2] / "tools/linux/openbf2-cpp"
CARDS = ("{137A0AB3-4288-9CAF-08EB-0007B258AFBA}", "{00000000-0065-0000-0000-000000000000}")

# Like the engine: one file per card under mods/bf2/cache for every mod, written only when absent.
CLIENT = r"""#!/bin/bash
while [ $# -gt 0 ]; do [ "$1" = +modPath ] && mod=$2; shift; done
file=$XDG_DATA_HOME/OpenBF2/mods/bf2/cache/${CARD}_3153_3/rashaderbm.cfx
mkdir -p "${file%/*}"
[ -e "$file" ] || echo "compiled from $mod" > "$file"
cat "$file"
"""


def play(home, game, card):
    environment = dict(os.environ, OPENBF2_CPP_HOME=str(home), CARD=card,
                       PATH=f"{home / 'tools'}{os.pathsep}{os.environ['PATH']}")
    environment.pop("OPENBF2_CPP_LOG_DIR", None)
    subprocess.run([str(LAUNCHER), game, "--window"], env=environment, check=True, timeout=30)
    return (home / "cpp-client/log/client.log").read_text().strip()


def main():
    with tempfile.TemporaryDirectory() as scratch:
        home = Path(scratch)
        (home / "game/pr-gaza2/mods/pr").mkdir(parents=True)
        (home / "game/bf2-demo-150/mods/bf2/Settings").mkdir(parents=True)
        client = home / "cpp-client/bin/bf2_client"
        client.parent.mkdir(parents=True)
        client.write_text(CLIENT)
        client.chmod(0o755)
        # A CI container may refuse a new network namespace, and nothing here opens a socket.
        (home / "tools").mkdir()
        for name, body in (("unshare", 'shift\nexec "$@"'), ("ip", "exit 0")):
            (home / "tools" / name).write_text(f"#!/bin/sh\n{body}\n")
            (home / "tools" / name).chmod(0o755)

        # An install from before the split: one real folder holding Battlefield 2's sets.
        shared = home / "cpp-client/state/OpenBF2/mods/bf2/cache"
        for card in CARDS:
            (shared / f"{card}_3153_3").mkdir(parents=True)
            (shared / f"{card}_3153_3/rashaderbm.cfx").write_text("compiled from mods/bf2\n")

        for card in CARDS:
            for game, mod in (("gaza", "mods/pr"), ("oman", "mods/bf2"), ("gaza", "mods/pr"),
                              ("greatwall", "mods/bf2")):
                found = play(home, game, card)
                assert found == f"compiled from {mod}", f"{game} on {card} read: {found}"

        kept = list((home / "cpp-client/state/shaders").glob("shared-*/*/rashaderbm.cfx"))
        assert len(kept) == len(CARDS), f"the shared folder was not kept aside: {kept}"
    print("ok: each game reads only its own shaders on both cards")


if __name__ == "__main__":
    main()
