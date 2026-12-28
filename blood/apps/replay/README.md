# replay: step the Blood client through a recording

A program without a window. It reads a recording of the C++ client, steps the Blood client's world
once per tick, and writes the Blood client's own record in the same format (`blood/pkg/recorded`,
`Code/ClientRecord/Format.h`). Each tick's recorded packets and actions reach the client's group 1
and group 2 files; because the network input is not built yet (J3), they are only counted there for
now and the report says those groups are not built:

```sh
blood build replay.main -o /some/folder/blood-replay
blood-replay gaza.record                 # writes blood-gaza.record beside it
blood-replay gaza.record --out other.record
```

The report printed at the end names the 14 groups in the format's order. A group no join fills yet
is written empty (a `u32` count of 0; `own` and `round` as zero bytes) and its line says `not built`,
never `same`. A recording without its end mark is used up to its last whole tick and the program
says so. A cut or damaged recording is refused at its tick with status 1.

## One file per group

| Group | File | Filled by |
|---|---|---|
| 0 names | `names.blood` | J2, J3, J4, BF-82, BF-112, J1 |
| 1 received | `received.blood` | J3 (packets fed to the client) |
| 2 actions | `actions.blood` | J3 (actions given to the client) |
| 3 sent | `sent.blood` | J3 |
| 4 objects | `objects.blood` | J2 and J4 |
| 5 own | `own.blood` | J2 |
| 6 weapons | `weapons.blood` | J2 |
| 7 players | `players.blood` | J3 |
| 8 squads | `squads.blood` | J3 |
| 9 round | `round.blood` | J3 |
| 10 effects | `effects.blood` | J1 |
| 11 sounds | `sounds.blood` | BF-112 |
| 12 display | `display.blood` | BF-82 |
| 13 frames | `frames.blood` | J2 (camera) and J1 (drawn things) |

Each file has `<group>_built()`, `<group>_owner()` and `<group>_write(tick)`.
`<group>_built()` is false until its join fills the group; `report.blood` then reports the group as
not built and `report_status` never answers same. `received_give` and `actions_give` count each
tick's packets and actions until the network input exists. Until J3 drops the bridge,
`objects_feed` puts the recorded object rows into `game.World` directly, with their templates,
network ids, parents and absolute places; `objects_write` still writes the group empty and says not
built.

`check_world` compares Blood's world with the recorded object rows of a tick and names the first
difference by tick and field (`objects <key> place[9]`, `network`, `parent`, `template`). `replay`
prints any difference and returns status 1. What the world does not hold yet (flags, speed, turning,
hit points, state) is filled and compared by J2.

## Checks

```
blood test apps/replay
```

Its tests use made-up recordings only; no game file and no real recording are kept here.
