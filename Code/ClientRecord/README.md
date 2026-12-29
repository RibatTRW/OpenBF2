# Recordings of the C++ client

With `BF2_CLIENT_RECORD=<file>` the C++ client writes down, tick by tick, what it receives, sends,
holds, plays and draws. The file is the measure for another client: given the same packets, it has to
hold the same values.

This is a chosen addition, not recovered code. It is built into the Linux client only. Without the
variable the client opens no file and does nothing new.

| Where | What |
|---|---|
| `Recorder.cpp` | Collects the values and writes the file |
| `Format.h` | The byte layout in C++; the tests write with it too |
| `Hooks.h` | The calls the engine makes |
| `read.py` | Reads, checks and compares recordings; other programs can import it |
| `play.py` | Joins the client to a server on this computer and plays an input script |
| `sessions/` | The input scripts of the two recorded sessions |
| `check.sh` | The checks |

The calls stand where each thing happens: packets, actions and the end of a tick in `GameClient.cpp`,
the end of a frame in `BF2Engine.cpp`, effects in `EffectBundle.cpp`, sounds in `BfSoundEngine.cpp`
and drawn objects in `ObjectDrawer.cpp`.

## Record and read

```sh
Code/ClientRecord/play.py --server SERVER --client CLIENT --game GAME --out OUT --record \
    --map gaza_2 --mode gpm_coop --settings ssbots.con --set 'sv.roundsPerMap 3' \
    --set 'sv.timeLimit 270' --input Code/ClientRecord/sessions/on-foot.txt
Code/ClientRecord/check.sh OUT
Code/ClientRecord/read.py show OUT/client.record --tick 3000
Code/ClientRecord/read.py compare OUT/client.record OTHER/client.record
```

`play.py --help` says what each folder has to hold. SERVER must be a copy of your own, because
`play.py` writes two settings files into it. Its files and folders need names in small letters, outside
`python`: the Linux server asks for them that way. A server with the lists `std_archive.md5`,
`std_archive_mod.md5`, `bst_archive.md5` and `bst_archive_mod.md5` refuses a client whose game files
are not exactly the ones listed; without them it does not check. CLIENT needs one saved player profile,
which joins, and gets a made-up game key when it has none. Both programs run in a network of their own,
so no port of this computer is used. The input commands are in `docs/macos-c-input-script.md`;
`play.py` adds `include NAME N`, the lines of the script NAME beside it N times, and after `--seconds`
it writes `TIME IS OVER` to the client's log, for a script to wait on.

| Session | What the player does |
|---|---|
| `sessions/on-foot.txt` | On foot on gaza_2 with a rifle, a side arm and grenades, across a change of round |
| `sessions/in-vehicles.txt` | On Gulf_of_Oman: walks to a jeep or a tank, drives, fires, changes seats, leaves it |

Recordings hold names and packets of a game session. Keep them, the logs and the pictures outside the
repository.

A client that joins a server gets its packets over the network. A client that hosts its own game does
not run `GameClient`, so it writes no ticks.

## The file

Little-endian, no padding. `f32` is the exact bits of the client's float. A text is a `u16` length and
its bytes.

| Part | Bytes |
|---|---|
| Header | `BF2CLIEN`, `u16` version, now 1 |
| Tick, repeated | `u32` length of what follows, `u32` tick, `u8` steps, `u32` checksum of those five bytes, then the 14 groups |
| Group | `u8` number, `u32` length, content, `u32` checksum of the content |
| End | `u32` 0 |

A checksum is the CRC-32 of zlib. The tick is the engine's tick count, 30 a second. Steps is how many
ticks this update covered; it is above 1 when a frame took longer than a tick. A tick is written at the
end of the update, before the frame is drawn, so its frames, effects and sounds are the ones since the
tick before. A file without the end mark was cut, or its client did not end by itself.

| No. | Group | Content |
|---|---|---|
| 0 | names | `u16` count, texts. New names; the others refer to them by index, counted from the start of the file |
| 1 | received | `u32` count, each a `u16` length and the payload of a data packet, without its 9-byte header |
| 2 | actions | `u32` count, action rows: what the player did, as it is queued for the server |
| 3 | sent | Like received |
| 4 | objects | Changes of object rows |
| 5 | own | One row, or empty while no map is loaded |
| 6 | weapons | Changes of weapon rows |
| 7 | players | Changes of player rows |
| 8 | squads | Changes of squad rows; the key is team × 100 + squad |
| 9 | round | One row, or empty while no map is loaded |
| 10 | effects | `u32` count, effect rows: every effect bundle that started |
| 11 | sounds | `u32` count, sound rows: every sample that started |
| 12 | display | Changes of display variables; the key is the index of the name |
| 13 | frames | `u32` count, frame rows: every frame since the tick before |

**Changes** are a `u32` count and that many pairs of a `u32` key and its row, then a `u32` count and
the keys that are gone. A thing that did not change is not repeated. `read.py`'s `states()` puts them
together again.

### Rows

Object ids are the client's own and differ from the server's; `network` is the id both share. An id of
`0xFFFFFFFF` means no object, a name or network id of `0xFFFF` means none. `place` is twelve `f32`:
right, up, forward and position in metres.

| Row | Fields |
|---|---|
| Object | `u8` kind (0 soldier, 1 vehicle, 2 seat or turret of a vehicle, 3 projectile, 4 another object the server shares), `u16` network, `u16` template name, `u32` parent, `u32` engine flags, place, `f32`×3 speed in m/s, `f32`×3 turning, `f32` hit points, `u8` a soldier's pose or the team of a kind 1 or 2 |
| Own | `u32` player, `u32` soldier, `u32` what the player controls, `i32` seat, `u32`×3 weapons in hand, `i32` item, `f32` stamina, `u8` first person, `f32` opening angle in radians |
| Weapon | `u16` network, `u16` template name, `u32` parent, `i32` rounds in the magazine, `i32` magazines, `u8` flags (1 firing, 2 reloading), `i32` tick of the shot, `f32` heat, `f32` deviation, `i32` zoom |
| Player | `u16` name, `u8` team, `u8` squad, `u16` flags (1 bot, 2 alive, 4 man down, 8 commander, 16 squad leader, 32 connected, 64 the local player), `i32` kit, `i32` spawn group, `u32` spawn tick, `u32` ping, `u32` soldier, `u32` what they control, `i32` score, `i32`×6 counts, `i32` rank |
| Squad | text name, `u8` locked, `i32` leader, `i32` spawn group |
| Round | `u8` game status, `u8` begin-round state, `f32` seconds to the next change, `u8` winner, `u8` kind of victory, `i32`×2 tickets, `u8` count of flags, then for each `u32` id, `u8` team, `u8` capturing state, `f32` take-over counter |
| Action | `i32` index, `i16`×6 axes, `u32` buttons low, `u32` buttons high, `u8` flag |
| Effect | `u32` object, `u16` template name, `u32` parent, place |
| Sound | `u16` file name, `i32` sample, `u8` placed, `f32`×3 position |
| Display | `u8` type, then 0 `u8` bool, 1 `i32`, 2 `f32`, 3 text, 4 text of `u32` characters |
| Frame | `u32` microseconds since the recording started, the camera's place, `f32` opening angle, `f32` aspect, `f32` near and `f32` far plane in metres, `u8` 1 when a list follows |
| Drawn | `u32` object, `u16` network, `u16` template name, place as drawn |

The list of a frame is a `u32` count and its drawn rows. One frame in every 450 ticks has it: about 40
in ten minutes.

### What to know

- A player's six counts are the six numbers before the rank in the client's score record. The code
  does not say what each means, so they have no names here.
- The tick count starts again at zero when a map loads, also for the next round, and it stands still
  while the map loads. So one file can hold a tick number several times: go through it in its order.
  `show --tick` gives the first of them. After a frame that took too long, and when the client follows
  the server's clock, the count can move further than the steps say.
- Objects built ahead of use wait at the origin of the map until the game needs them. They are left out.
- An object that only this client knows, such as a tree or a shell case, is left out of the objects.
  It is in the list of drawn things.
- The own row says which three weapons are in hand; their rounds and heat are in the weapon rows.
- `read.py compare` matches things by the client's own ids and compares the names in their order, so it
  suits two files with the same ids. Two different clients number their objects differently: read both
  with `states()` and match objects and weapons by `network`.
- Two sessions with the same script are not equal. Bots and the network's timing differ. Compare
  another client by giving it the received packets of the recording.
