# The local bridge

A client written in Blood plays on the C++ server through one local socket. The client is in Blood;
the server and its bots are in C++. The server keeps movement, bullets, damage, bots and score. The
client sends keys and choices, and draws what it is told.

The bridge is a chosen addition, not recovered code. It is built into the Linux server only and does
nothing unless `BF2_BLOOD_BRIDGE` is set.

| Where | What |
|---|---|
| `Code/BloodBridge/BloodBridge.cpp` | The server's half |
| `Code/BloodBridge/Wire.h` | The byte layout in C++ |
| `blood/pkg/bridge/` | The client's half: messages, socket, recordings and a test player without graphics |
| `Code/BloodBridge/check.sh` | The checks |
| `blood/pkg/bridge/testdata/` | Made-up messages for the tests, and the script that writes them |

`Code/BF2/Game/Main/BF2Engine.cpp` holds the one call, around the game's step. It queues the
client's input before the step and sends the result after it.

## Run it

```sh
export BF2_BLOOD_BRIDGE=/tmp/openbf2-bridge.sock   # the same path for both
./bf2 +modPath mods/pr +ai 1 +config <settings> +mapList <map list>
bridge play 90 --record gaza.bin                   # blood build bridge_check.main -o bridge
```

| Variable of the server | Meaning |
|---|---|
| `BF2_BLOOD_BRIDGE` | Socket path, at most 107 bytes. The bridge is off without it. |
| `BF2_BLOOD_BRIDGE_NAME` | The player's name; `Player` by default. |
| `BF2_BLOOD_BRIDGE_LOG` | A file for every soldier's place, kit, weapon, aim and zoom on every tick, bodies too, for the checks. |

The socket has no password: whoever can write to its path can play as the local player. Put it in a
folder only you can open.

## Rules of the link

- One Unix datagram socket, little-endian. The first byte is the version (2), the second the type.
- The client binds a socket file of its own and connects to the server's path. Its first input
  message joins the player, on the highest free id below 255. The player stays when the client goes,
  and a second client takes them over.
- The server sends one state per tick, 30 a second, and never waits for the client. It drops a state
  that does not fit the socket's queue.
- The client sends input 60 times a second. When input stops for half a second, the server lets go
  of every key.
- A server that stops reading for a while is busy, not lost: the client drops an input that does not
  fit the queue, and repeats a tapped button until a message got through. Only a closed socket ends the
  link.
- `tools/linux/bf2-blood` makes an empty file named like the server's socket with `.stopped` after it
  when the server ends first. A client that finds no server looks for it and stops waiting.
- Between rounds the server loads the level again and sends nothing meanwhile, which took four seconds
  on the map Gaza. The link and the player stay. Ticks start again at 0.
- A side that has lost every flag it can spawn at has an empty list of spawn points, and its players
  wait.
- The server refuses an input message with another version, type or length, or with a number that is
  not finite. The Blood half refuses the same, a message cut short, and one with bytes left over.
- Positions are metres, Y up, left-handed. A rotation is yaw, pitch, roll in degrees, as the game's
  scripts write it: yaw 0 looks along +Z and grows toward +X; a positive pitch looks down.
- An index of 65535 names nothing.

## Server to client

**State, type 1, every tick.** tick `u32`; tickets of team 1 and 2 `u16` x2; flag count `u8`; the
team that holds each flag `u8`; then the player's own part, the entity count `u16` and the entities.

| Own player | Type | |
|---|---|---|
| entity | `u16` | The player's soldier; in a vehicle, still the soldier in its seat |
| alive | `u8` | 0 while dead or man down |
| health | `f32` | |
| magazine | `u16` | Rounds left in it |
| spare magazines | `u16` | |
| weapon | `u16` | Index of its name |
| can spawn | `u8` | 1 when the wait is over and the team has tickets |
| seconds to spawn | `f32` | |

| Entity | Type | |
|---|---|---|
| id | `u16` | The engine's network id |
| kind | `u8` | 0 soldier, 1 vehicle, 2 projectile |
| team | `u8` | |
| flags | `u16` | 1 firing, 2 crouching, 4 prone, 8 reloading, 16 sprinting, 32 in air |
| name | `u16` | Index of its template's name |
| position | 3 `f32` | |
| rotation | 3 `f32` | For a soldier with a player, where they look |
| health | `f32` | |

A soldier, kind 0, has five more fields. They end the entity, and no other kind has them. That he reloads
is flag 8.

| Soldier | Type | |
|---|---|---|
| kit | `u16` | Index of its template's name |
| kit number | `u8` | Which part of the kit's mesh he wears: one mesh holds the parts of many kits |
| weapon | `u16` | Index of the name of the weapon in his hands |
| aim | `f32` | Degrees between level and his view, positive looking down, which the engine bends his upper body by, before its limits |
| zoom | `u8` | 0, or the step of aiming his weapon is at |

The dead have dropped both, so their kit and weapon are 65535.

The other messages come when the client joins, when they change, and when it asks with button 2048.
Each replaces what came before, except names, which only grow.

- **Names, type 2.** first index `u16`, count `u16`, then each name as a length `u8` and its bytes.
  A name always comes before the first message that uses it.
- **Flags, type 3.** count `u8`, then id `u16`, name `u16`, position 3 `f32`. A state lists the
  holders in this order.
- **Spawn points, type 4.** count `u16`, then id `u16`, team `u8`, flag index `u8` (255 for none),
  position 3 `f32`. Only the points the player can choose now, so their team is the player's team.
- **Kits, type 5.** count `u16`, then team `u8`, slot `u8`, name `u16`.

Two more come only to a client that holds button 4096 in its messages, so a client that does not
know them never sees them.

- **Own team, type 7.** team `u8`. When the client first asks and when it changes.
- **Event, type 6.** Once for each thing that happened, after the state of that tick. tick `u32`,
  what `u8`, own `u8`, team `u8`, victim's team `u8`, killer `u16`, victim `u16`, weapon `u16`.

| What | | Filled in |
|---|---|---|
| 1 | The player hit somebody | own, team, killer. The engine keeps one mark a tick and does not say who was hit. Only with the server's own setting `sv.hitIndicator 1`. |
| 2 | Somebody died | All. Killer and victim are players' names; the weapon is its template's name. Without one it is the vehicle's, which on foot is the soldier's own. |
| 3 | The round ended | team: the winner's, or 0 |

  Own is 1 when the player did it, 2 when the player died, 3 for both, 0 for neither. A name that is
  not there is 65535 and a team that is not there is 0. Somebody who falls wounded counts as dead, as
  on the game's own score board.

One more comes only to a client that holds button 8192.

- **Impact, type 8, 50 bytes.** Once for each round that reached something, after the state of that tick.
  tick `u32`, what `u8`, how `u8`, round `u16`, own material `u16`, other material `u16`, position,
  normal and direction 3 `f32` each. What is 0 for a round that landed and 1 for one that blew up, whose
  own material is that of its charge. How is 0 for a round that goes in and 1 for one that bounces off. The
  round is its template's name, and the two materials pick the effect in the game's
  `materialmanagersettings.con`.

## Client to server

**Input, type 16, 30 bytes.** sequence `u32`, buttons `u32`, forward `f32`, sideways `f32`, yaw
`f32`, pitch `f32`, weapon slot `u8`, kit `u8`, spawn point `u16`.

- Buttons: 1 fire, 2 alternate fire, 4 jump, 8 crouch, 16 lie down, 32 sprint, 64 reload, 128 use,
  256 drop, 512 give up, 1024 switch team, 2048 send the tables again, 4096 send events and the own
  team too, 8192 send impacts too. A tap shorter than a tick still counts.
- Yaw and pitch are running totals of how far the player has turned. The server turns the soldier by
  the change since the last message, through the engine's mouse input. A lost message therefore loses
  no movement, and recoil stays the server's. The view to draw is the own entity's rotation.
  It can differ from the total: a soldier who stands still turns only the head for 40 degrees, and
  then the engine turns the body too, faster than the mouse.
- Weapon slot 1 to 9 draws that weapon when the number changes; 0 changes nothing. The slot in hand
  sent again after a 0 changes the rate of fire, as pressing its key again does.
- Kit is a slot from the kits message, or 255. Spawn point is an id from the spawn points message, or
  0. The player spawns there as soon as the server allows it. The server keeps the last id, and 0 does
  not take it back, so the client sends one only once the state says that the player can spawn.

## Recordings

The eight bytes `BF2REC01`, then for each message: microseconds since the start `u64`, size `u32`,
and the message as the server sent it. `bridge check FILE` says what a recording holds, and
`bridge soldiers FILE OUT` writes its soldiers as lines. A recording of another version is refused.

## Not there yet

- How far a soldier's body is turned away from his view. The engine twists the spine by it; the message
  has only the view.
- Flying: the mouse turns a soldier or a turret, but does not reach an aircraft's roll and pitch.
- The player has no voice session.
- Changing seats, radio, squads and commander orders have no button.
- Bullets have no network id in this engine, so only projectiles with one are sent.
