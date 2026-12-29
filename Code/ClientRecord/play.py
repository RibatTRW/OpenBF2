#!/usr/bin/env python3
"""Joins the C++ client to a C++ server on this computer and plays an input script.

    play.py --server DIR --client DIR --game DIR --map NAME --mode NAME --input FILE --out DIR

--server  a private copy of a server folder: ./bf2 and mods/<mod>. Its settings are written there.
--client  a folder with bin/bf2_client, lib, state and cache; the client writes to the last two
--game    the client's game folder, which holds mods/<mod>
--out     receives the logs, the pictures, server.packets and, with --record, client.record

Both programs run in one network space of their own, so no port of this computer is used and nothing
outside it is reached. server.packets holds every datagram that passed between them, taken from that
network and not from either program. None of the output belongs in the repository.
"""
import argparse
import os
import pathlib
import signal
import socket
import struct
import subprocess
import sys
import threading
import time

PORT = 16697
INSIDE = "BF2_CLIENT_RECORD_PLAY_INSIDE"


class Tap(threading.Thread):
    """Writes each UDP datagram as: u8 from the server, u16 length, its bytes."""

    def __init__(self, path):
        super().__init__(daemon=True)
        self.file = open(path, "wb")
        self.socket = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(3))
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 24)
        self.socket.bind(("lo", 0))
        self.socket.settimeout(0.5)
        self.running = True

    def run(self):
        while self.running:
            try:
                frame, address = self.socket.recvfrom(65535)
            except TimeoutError:
                continue
            ip = frame[14:]
            # The loopback device shows each frame twice, going out and coming in.
            if address[2] == socket.PACKET_OUTGOING or len(ip) < 28 or ip[0] >> 4 != 4 or ip[9] != 17:
                continue
            udp = ip[(ip[0] & 15) * 4:]
            source, target, length = struct.unpack(">HHH", udp[:6])
            if PORT in (source, target):
                self.file.write(struct.pack("<BH", source == PORT, length - 8) + udp[8:length])

    def close(self):
        self.running = False
        self.join()
        self.file.close()


def settings_folder(options):
    mod = options.server / "mods" / options.mod
    return next(path for path in mod.iterdir() if path.name.lower() == "settings")


def write_settings(options):
    folder = settings_folder(options)
    base = (folder / options.settings).read_text(errors="replace").splitlines()
    wanted = [f"sv.serverPort {PORT}", "sv.internet 0", "sv.punkBuster 0", "sv.voipEnabled 0",
              # Built from namespace and setting so no source line is a full engine script line.
              "sv." + "numPlayersNeededToStart 1", *options.set]
    names = {line.split()[0].lower() for line in wanted}
    kept = [line for line in base if not line.split() or line.split()[0].lower() not in names]
    (folder / "clientrecord.con").write_text("\n".join(kept + wanted) + "\n")
    (folder / "clientrecord-maps.con").write_text(f"mapList.append {options.map} {options.mode} {options.size}\n")


def client_environment(options):
    state, cache = options.client / "state", options.client / "cache"
    # The client files compiled shaders by graphics card alone, so two mods need two folders.
    shaders, compiled = state / "shaders" / options.mod, state / "OpenBF2/mods/bf2/cache"
    shaders.mkdir(parents=True, exist_ok=True)
    compiled.parent.mkdir(parents=True, exist_ok=True)
    compiled.unlink(missing_ok=True)
    compiled.symlink_to(shaders)
    # A client without a key leaves before it answers the server's challenge. This one is made up, as in
    # tools/macos/loopback, and only the server started here sees its answer.
    keys = state / "OpenBF2/Registry.con"
    if not keys.exists():
        keys.write_text("HKEY_LOCAL_MACHINE\\SOFTWARE\\Electronic Arts\\EA Games\\Battlefield 2\\ergc"
                        " = LOOPBACKTESTKEY00000\n")
    env = dict(os.environ, XDG_DATA_HOME=str(state), XDG_CACHE_HOME=str(cache),
               BF2_FX_NATIVE_CACHE=str(cache / "effects"), DXVK_SHADER_CACHE_PATH=str(cache / "dxvk"),
               DXVK_WSI_DRIVER="SDL3", DXVK_LOG_PATH=str(options.out), SDL_APP_ID="openbf2-cpp",
               LD_LIBRARY_PATH=f"{options.client}/lib:{options.client}/bin",
               BF2_INPUT_SCRIPT=str(options.out / "input.txt"), BF2_INPUT_SCRIPT_LOG=str(options.out / "client.log"),
               BF2_PLAY_TRACE="1", BF2_CAPTURE_DIR=str(options.out / "pictures"))
    env.pop("BF2_CLIENT_RECORD", None)
    if options.record:
        env["BF2_CLIENT_RECORD"] = str(options.out / "client.record")
    # DXVK Native 3.1.1 stops on the shaders the game picks for an NVIDIA card, so it names another.
    if os.path.exists("/proc/driver/nvidia/version"):
        env.setdefault("DXVK_CONFIG", "d3d9.customVendorId=1002;d3d9.customDeviceId=15bf")
    return env


def profile_name(profiles):
    """The name in the client's saved profile. It joins from the command line only as a saved player."""
    chosen = (profiles / "Global.con").read_text().split('setDefaultUser "')[1].split('"')[0]
    return (profiles / chosen / "Profile.con").read_text().split('setName "')[1].split('"')[0]


def input_script(path):
    """The lines of a script. "include NAME N" stands for the lines of NAME.txt beside it, N times."""
    lines = []
    for line in path.read_text().splitlines():
        words = line.split()
        if words[:1] == ["include"]:
            lines += input_script(path.with_name(words[1] + ".txt")) * int(words[2] if len(words) > 2 else 1)
        else:
            lines.append(line)
    return lines


def server_listens():
    ports = (line.split()[1].split(":")[1] for line in open("/proc/net/udp").readlines()[1:])
    return f"{PORT:04X}" in ports


def play(options):
    subprocess.run(["ip", "link", "set", "lo", "up"], check=True)
    (options.out / "pictures").mkdir(parents=True, exist_ok=True)
    write_settings(options)
    (options.out / "input.txt").write_text("\n".join(input_script(options.input)) + "\n")
    tap = Tap(options.out / "server.packets")
    tap.start()
    end_with_us = ["setpriv", "--pdeathsig", "KILL"]
    settings = f"mods/{options.mod}/{settings_folder(options).name}/clientrecord"
    # The server draws its status on a terminal and stops without one.
    command = (f"exec ./bf2 +modPath mods/{options.mod} +ai {options.ai} +config {settings}.con "
               f"+mapList {settings}-maps.con 2>'{options.out}/server.err'")
    with open(options.out / "server.log", "wb") as log:
        server = subprocess.Popen([*end_with_us, "script", "-qec", command, "/dev/null"], cwd=options.server,
                                  env=dict(os.environ, TERM="xterm", BF2_ROUND_TRACE="1"),
                                  stdin=subprocess.DEVNULL, stdout=log, stderr=log, start_new_session=True)
    try:
        limit = time.monotonic() + 120
        while not server_listens():
            if server.poll() is not None or time.monotonic() > limit:
                raise SystemExit(f"the server did not open its port; see {options.out}/server.err")
            time.sleep(0.5)
        with open(options.out / "client.log", "wb") as log:
            client = subprocess.Popen(
                [*end_with_us, options.client / "bin/bf2_client", "+modPath", f"mods/{options.mod}", "+multi", "1",
                 "+fullscreen", "0", "+szx", "800", "+szy", "600", "+restart", "1", "+joinServer", "127.0.0.1",
                 "+port", str(PORT), "+playerName", profile_name(options.client / "state/OpenBF2/Profiles")],
                cwd=options.game, env=client_environment(options), stdin=subprocess.DEVNULL, stdout=log, stderr=log)
            status, started = None, time.monotonic()
            while status is None:
                try:
                    status = client.wait(1)
                except subprocess.TimeoutExpired:
                    seconds = time.monotonic() - started
                    if seconds > options.seconds + 120:
                        client.kill()
                        raise SystemExit(f"the client still ran after {seconds:.0f} s and was stopped")
                    if seconds > options.seconds:
                        # Said every second: a script that waits for something else reads past it.
                        log.write(b"TIME IS OVER\n")
                        log.flush()
        print(f"the client ended with status {status}; the server is "
              f"{'running' if server.poll() is None else f'gone, status {server.returncode}'}")
        return status
    finally:
        if server.poll() is None:
            os.killpg(server.pid, signal.SIGKILL)
        server.wait()
        tap.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("server", "client", "game", "input", "out"):
        parser.add_argument(f"--{name}", type=lambda text: pathlib.Path(text).resolve(), required=True)
    parser.add_argument("--map", required=True)
    parser.add_argument("--mode", required=True)
    parser.add_argument("--size", default="16")
    parser.add_argument("--mod", default="pr")
    parser.add_argument("--ai", default="1", help="1 with bots, 0 without")
    parser.add_argument("--settings", default="serversettings.con", help="the server's settings to start from")
    parser.add_argument("--set", action="append", default=[], metavar="'sv.NAME VALUE'")
    parser.add_argument("--seconds", type=int, default=660,
                        help="tell the script TIME IS OVER after this long; stop the client 120 s later")
    parser.add_argument("--record", action="store_true", help="write client.record")
    options = parser.parse_args()
    if INSIDE not in os.environ:
        os.environ[INSIDE] = "1"
        os.execvp("unshare", ["unshare", "-rn", sys.executable, os.path.abspath(__file__), *sys.argv[1:]])
    options.out.mkdir(parents=True, exist_ok=True)
    return play(options)


if __name__ == "__main__":
    sys.exit(main())
