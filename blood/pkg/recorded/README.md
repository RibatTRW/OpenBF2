# recorded: the client recording format in Blood

Reads and writes recordings of the C++ client in the layout of `Code/ClientRecord/Format.h` and its
README. Little-endian, no padding; every float is kept as its exact bits.

| File | What |
|---|---|
| `format.blood` | constants, the row and group structs, `Recording`, `Tick` and `name_text` |
| `reading.blood` | `read(bytes) -> Recording`, refusing a cut or damaged file with the tick it failed at |
| `writing.blood` | `write(recording) -> Vec<u8>`, including the end mark |
| `recorded_tests.blood` | made-up recordings: hand-built empty file, every group round trip, refusals |

The header, tick frame, the 14 groups and their order are those of version 1. A display change or removal whose key is not in the names table read so far is refused at that tick, as `read.py` refuses it. A file cut exactly
after a whole tick is read as far as its ticks and `Recording.has_end_mark` is false; a cut inside a
tick or a wrong checksum is refused (`Damaged`) naming that tick. `Damaged.after` means the failure
lies after the named last whole tick.

A recording reads and writes back byte for byte:

```rust
let once = recorded.write(recording)
let back = recorded.read(once)?
assert recorded.write(back) == once
```

No game file and no real recording is used in its tests:

```
blood test pkg/recorded
```
