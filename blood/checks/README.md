# Checks

## Completeness check

`complete.py` is the check of plan-client.md section 5: one table saying whether the client built in Blood
is complete against the C++ client. It changes no game code.

    python3 blood/checks/complete.py [--recordings DIR] [--pictures DIR] [--client-list FILE] [--work DIR]

| Row | What it compares |
| --- | --- |
| Files | every file of `client_sizes.py` in a client system is followed in Blood or on the exception list |
| Replay | both recorded sessions into Blood: objects, own soldier and vehicle, weapons, players and squads, round, camera, effects, sounds and display on every tick |
| Sent | the bytes both clients send for the same actions |
| Values drawn | the list of drawn things at 40 chosen frames |
| Pictures | 20 places and 20 moments of play: no more than two C++ pictures of the same view differ |
| Hands | one script presses every key binding and opens every menu, display and map page in both clients |
| Live | 30 minutes on Gaza and Gulf_of_Oman on the unchanged C++ server without the bridge |
| Broken copy | one Blood line broken per row makes that row say different |

A row says `same`, `different`, `not built` or `not checked`. A row without its recording, reference pictures
or Blood code never says `same`: a missing recording or picture says `not checked`, and a missing Blood side
says `not built`. The command prints `complete` and exits 0 only when every row says `same`.

`complete-files.tsv` is the client file list copied from `client_sizes.py` (1,763 files, 362,373 lines
without blanks and comments); `--client-list` checks it against a `client-files.txt` exported by
`client_sizes.py`. `complete-coverage.tsv` names the Blood file and anchor line that currently follows each
covered client file, or the exception-list category; `complete_files.py` reads both. An unnamed file counts
as a difference, and so does a followed claim whose Blood file is missing or whose anchor line no longer
occurs exactly once. The exception list is the one plan-client.md section 5 names: voice chat; internet
server list and accounts; PunkBuster; rumble; the editor, light map making and debug tools; hosting inside
the client's own process; Direct3D and Metal.

`complete_record.py` reads and writes the recording format of `Code/ClientRecord` (BF2CLIEN version 1,
tick and group CRC-32) and compares two recordings by tick and field. `--recordings DIR` expects the two C++
sessions (names containing `gaza`/`on-foot` and `oman`/`gulf`/`vehicle`, or two `*.record` files) and each
Blood replay recording beside them as `blood-<name>.record`. `--pictures DIR` reads `views.tsv` (20 `place`
and 20 `moment` rows) with `cpp-<name>-1.png`, `cpp-<name>-2.png` and `blood-<name>.png` per view. Without
these inputs the rows report `not checked` or `not built`; `Hands` and `Live` wait for the Blood menus and the
game's own network code. The Broken copy row runs each built row's damaged line in a scratch copy under
`--work`; rows whose Blood side or recording is not built yet say so.

The command's own tests are:

    python3 -m unittest blood/checks/test_complete.py -v

## Parity checks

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
| soldiers | bone matrices against the client's animation code |
| walk | walked paths against recorded C++ engine paths |
| bridge | the local messages between the C++ server and the Blood client, from both sides |
| game | how much two C++ rounds differ, tick by tick; Blood has no game logic beyond walking yet |
| pictures | the Blood viewer against the C++ client at its spawn screen camera |
| network | soldier positions the Blood client receives against the server's log; there is no Blood server yet |
| hud, sound, window | their own checks: they have no C++ counterpart |
