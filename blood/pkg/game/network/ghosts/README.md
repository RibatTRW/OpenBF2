# network/ghosts: what the server says of objects

Reads the part of a message that is about objects, and moves the objects between two messages. After `GhostManager.cpp`,
`NetworkableBase.cpp` and `GameClient::predictRemoteObjects`. Sending is not here.

| File | What is in it |
| --- | --- |
| `receive.blood` | one message: the own vehicle's state, then a record for each object, player or the score |
| `groups.blood` | which objects share one record, worked out when an object gets its id |
| `ring.blood`, `turns.blood`, `guess.blood` | the last four messages about an object, turns between two of them, and the guess for a moment |
| `seams.blood` | what is kept or called here until physics nodes, armour, seats and weapons have it themselves |

`network/soldier` reads and guesses soldiers, `network/simple` simple objects, weapons among them. A kit has an id, but the server
says nothing of it.

## How to use it

1. Whoever makes an object calls `ghosts.attach(w, id, kind, info)` when it has its place, node and armour, and then
   `game.network.add_object`, which tells `groups.blood`.
2. `ghosts.receive(w, stream)` reads a message. When it gives false, the client has to leave the server, and the reason is in
   `State.error` (a number that C++ gives too) or in `State.fault` (words, where C++ stops the game).
3. `ghosts.guess(w, time)` moves all objects, once for each tick.

Ids that are no objects go on to `rules/players`: `TEAMS` is the score, the others are players.

What a soldier shows is in `network.soldiers.list[id.at].shown`; `look_side` is how far the view is turned away from the body, and
`turn_left` how much of the body's turn is still to come.

## Another kind of object

`State.fault` says which kind a message was about when nothing here reads it yet. To add one, write its `attach`, `read`,
`start_again` and `guess` in a folder of its own, as in `network/simple`, and call them where `receive.blood`, `state.blood`,
`groups.blood` and `guess.blood` ask for the `Kind`.

## Not read yet

- How the own player is (`Player::setStateSync`): passed over by its length.
- Own moves that the server had not seen are not played again from the state it sent.
- The bones of a fallen soldier's body are passed over.

## Checks

```
<blood tool> test pkg/game/network
BLOOD=<blood tool> checks/parity.py --only receive
```

The second one lets the C++ classes write random messages, one session in five with damaged ones, and compares every field after each
message and each guess.
