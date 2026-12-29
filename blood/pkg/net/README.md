# net: the game's packets in Blood

`net` is the client's half of the game's own network protocol: it joins a server, keeps the connection,
sends the player's actions and gives out what the server sent, packet by packet. It follows the C++ client
(`DEDICATED=0`) in `Code/BF2/IO` and `Code/BF2/Game`. What is in the server's packets (events and objects)
is not read here yet.

| File | What it holds | C++ |
| --- | --- | --- |
| `bits.blood` | messages written and read bit by bit, packed vectors, directions and turns | `IO/BitStream.cpp` |
| `socket.blood` | every call to the system's sockets, behind plain functions | `UDPSocket.cpp` |
| `line.blood` | where datagrams travel: a socket or a recording | |
| `connection.blood` | packet numbers, which packets arrived, the queues, traffic | `SWConnection.cpp`, `PacketQueue.cpp`, `PacketBuffer.cpp` |
| `client.blood` | joining, pings, the server's clock, silence, leaving | `NetClient.cpp`, `PacketFilter.cpp` |
| `actions.blood` | what the player presses, repeated in three packets | `PlayerAction.cpp`, `PlayerActionManager.cpp` |
| `sender.blood` | when a packet goes out and how large it may be | `GameClient.cpp` (`transmit`), `ClientConnection.cpp` |
| `streams.blood` | bytes in memory and their packed form | `IO/Stream`, `ZUtil.cpp` |

To send packets another way, change `Line` in `line.blood`; nothing else knows about sockets.

## Use

```
let c = client(udp(false))                           // or client(played(read_recording(bytes)?))
let answer = c.join(address, Join { version: NETWORK_VERSION, mod_folder: "mods/toy" }, 3000)
let s = sender()
s.actions.has_player = true                          // once the server has made the player
// every frame:
c.pump()
while c.receive(mut message) == OK { ... }           // another answer says what happened instead
s.actions.add(action)
s.step(mut c, steps, seconds)
```

The program does the same from a shell. It never picks a server or a port by itself:

```
net join <address> <port> <mod folder> <seconds> [<recording>]
net play <recording>                                 # the same packets again, without a server
```

A server confirms packets only in what it sends itself, and the client stops at 30 unconfirmed ones, as in C++.
A server with nothing to say only answers pings: every 200 ms until the clock has settled, then every three
seconds. From then on about ten packets a second go out, not thirty, until the server speaks again.

## What is settled

These keep their names, arguments and answers. Code that reads events and objects can build on them:

- `Client`: `client`, `connect`, `join`, `is_joined`, `pump`, `receive`, `queue`, `send`, `close`, `shut_down`,
  `time`, `elapsed_ms`, and the fields `id`, `link` and `farewell`; `Join`; the answers `OK` to `WAITING`.
- `BitStream`: `stream`, `restart`, `open`, `clear`, `put`, `take`, `put_f32`, `take_f32`, `write_bits`, `read_bits`,
  `skip`, `at`, `room`, `byte_count`, `mark`, `set_position`, `set_write_position`, `reset_write_position`,
  `set_bit_size`, `clear_error`, `error`, `limit`, and the packed vectors, directions and turns.
- `Line`: `udp`, `played`, `write_recording`, `read_recording`; `Address`.
- `Action`, `Input`, `Actions` with `add`, `write` and `read`; `Sender` with `set_speed` and `step`.
- `MemStream`, `pack`, `unpack`.

These will change when events and objects are sent and read:

- `Sender.fill` writes one 0 bit each where the events and the objects belong, in that order after the actions.
- `Sender.pending` holds one bit for each part that said something, and `Sender.settle` only counts what
  arrived. Events and objects have to hear there which packets were lost.
- `receive` gives the whole payload. A server's packet starts with the actions' part, which is one 0 bit;
  events and objects follow in the same `BitStream`.
- `BitStream` has no rollback for an object that does not fit; C++ keeps one for its objects.

## Differences from C++

- A payload that is said to be longer than its packet is refused. C++ hands it out with whatever lies behind
  the packet in memory.
- C++ reads the socket on a thread of its own; here `pump` does, so a ping is answered up to a frame later.
- Up to 15 actions in one message are taken; C++ keeps six and writes past them for more.
- A stream in memory refuses to write behind its room and gives nothing behind its end.
- The shipped mistakes stay, such as the second player action that pushes the first one out, and the
  backward step of a seek from the end.

## Check

`blood test pkg/net` needs neither C++ nor a game. The comparison plays random calls through the C++ classes
and through `net script`, and compares every field after every call:

```
make -f <repository>/blood/pkg/net/check/oracle.mk ROOT=<repository> oracle   # in a folder outside it; needs g++
blood build net_check.main -o <folder>/net
python3 pkg/net/check/compare.py <folder>/oracle <folder>/net --work <folder>/scripts
BLOOD=<blood> python3 pkg/net/check/broken.py <folder>/oracle --work <folder>/broken
```

`compare.py` ends with 0 only when nothing differs; a script's damaged messages are flipped, cut, repeated or
made up, and both sides have to answer each the same way. The packets carry no checksum, so a flipped bit
inside a payload passes on both. `broken.py` breaks one line at a time in a copy, and
each has to be noticed.

Against a server, `net join` with 600 seconds or more has to end with exit code 0 and nothing lost, and `net play`
has to print the same `payloads` line from its recording. Use a server of your own on a free port.
