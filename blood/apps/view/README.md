# blood-gaza-view

Shows a level of the chosen mod (default Project Reality, `--mod pr`), `gaza_2` unless told otherwise, with a free camera. The program is written in
Blood; the C libraries it uses are SDL3, OpenGL and zlib.

```sh
cd blood
blood build view.main --release -o /some/folder/blood-gaza-view
BF2_BLOOD_DATA=/path/to/game /some/folder/blood-gaza-view
```

The game folder holds `mods/<the chosen mod>`; the default is `pr`. No game file is part of this repository.

Click the window to look around, move with W A S D, E and Q, hold Shift to go faster, and press Esc to quit.
`--help` lists the other keys and every option.

For checks:

- `--shots FILE DIR` saves a picture for each line `name x y z yaw pitch` of FILE and quits.
- `--tour --log --seconds 600` flies a fixed loop for ten minutes and prints, every second: the time, frames
  drawn, longest frame in milliseconds, memory in KiB, objects, draws and triangles.
- `--no-vsync` draws as fast as the computer can.
- `--mode gpm_cq --players 64` sets the map up for the big round, with its vehicles.

It ends with status 1 and one line that says why when the game folder or the level is missing or damaged.
