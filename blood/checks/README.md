# Parity checks

One command compares the Blood code with the C++ it follows and prints one table: part, check, cases,
differences, the damaged copy, time per case on each side and the result.

    BLOOD=<blood tool> blood/checks/parity.py

It needs Blood 0.0.25, g++, python3 and the game folder (`--data` or `BF2_BLOOD_DATA`, default
`~/Games/openbf2-blood/game/pr-gaza2`). Unpacked game files, built programs and recordings go to
`--work` (default: a temporary folder, removed at the end), which has to be outside the repository.
`--only terrain,walk` runs some parts. Without a game it takes about three minutes.

## Live checks

`--live` also runs the C++ game: two rounds on the C++ server for the network and whole-game checks, the C++
client twice for recorded inputs and pictures, the Blood viewer offscreen and the window check. Run it alone
and under a memory limit; windows open on workspace 4 under Hyprland without taking focus:

    flock <heavy lock> systemd-run --user --scope -p MemoryMax=8G blood/checks/parity.py --live --work <folder>

It needs the installed C++ server and client next to the game folder (`blood-client/server`,
`cpp-client`), gdb, and a desktop session. Rounds use a network of their own, so no port is taken.

## What a row means

| Result | Meaning |
| --- | --- |
| same | no difference, and the damaged copy was caught |
| DIFFERS | at least one case differs |
| UNPROVEN | no difference, but the damaged copy was not caught, so the check proves nothing |
| measured | a C++ baseline with nothing to pass or fail |
| not run | the note says why |

The command exits 1 when any row is DIFFERS or UNPROVEN, or a part fails to run.

A damaged copy is the same check with one line of the Blood code (or, for the server's side of a message,
of the C++ header) changed in a scratch copy. Each part's `DAMAGE` names the line; a damage whose line no
longer occurs exactly once stops the part instead of passing.

No difference is allowed, except in `pictures`, where the allowance is measured from two C++ pictures of
the same place. Never raise it to make a check pass.

## Parts

| Part | What is compared |
| --- | --- |
| terrain | ground height against the engine's `HeightmapCluster.cpp` and `Heightmap.cpp`, at fixed points and at points a running client asked about; the part's own tests |
| archives | which archive gives every path, its size, CRC and bytes, against `FileManager.cpp` and `ZipArchive.cpp` |
| scripts | every command and placement of gaza_2 against `IO/Console/Console.cpp` |
| meshes | every gaza_2 mesh, with decoded vertices, indices and texture slots, against the C++ loader |
| soldiers | bone matrices, with the upper body following the aim, against the client's animation code; with `soldiers.bin` among the recordings, also for ten soldiers of that match |
| walk | walked paths against recorded C++ engine paths |
| bridge | the local messages between the C++ server and the Blood client, from both sides, with each soldier's kit, weapon, aim and zoom |
| game | how much two C++ rounds differ, tick by tick; Blood has no game logic beyond walking yet |
| pictures | the Blood viewer against the C++ client at its spawn screen camera |
| network | the soldiers the Blood client receives, with their places, kits, weapons and aim, against the server's log; there is no Blood server yet |
| objects | made-up scripts of creating, linking, moving, ticking and deleting, with events, network ids and players: every call and field against `ObjectManager.cpp`, `Object.cpp`, `Bundle.cpp`, `EventManager.cpp`, `NetworkManager.cpp` and `PlayerManager.cpp`; the part's own tests |
| ammunition | made-up weapons, every field after every call, against `AmmoComp.cpp` and its two kinds |
| variables | every HUD variable name, type and first value, then lookups, string updates, radius checks and kit unlock blinking, against `HudInformationLayer.cpp`, `EventManager.cpp`, `HudBlinker.cpp` and `StringUtil.cpp`; the five HUD component templates, their scripts and the runtime parts' sound calls, against `Code/BF2/Game/Objects/*HudCompTemplate.cpp` |
| hud, sound, window | their own checks: they have no C++ counterpart |
