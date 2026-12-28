# blood-play

Plays Gaza against 16 bots. The client uses its mod resources from the chosen mod folder (`--mod NAME`, default `pr`).
The client is written in Blood. The server and its bots are this repository's C++ dedicated server (Project Reality);
the two talk over a local socket (`Code/BloodBridge/README.md`).

`tools/linux/bf2-blood` starts both together with the Project Reality server, full screen or with `--window` in a window,
and closing the window ends both. Options after `--` are passed to this program, such as `-- --mod bf2`.
To install it for the current user, with an app menu entry named "Project Reality in Blood":

```sh
cd blood
blood build play.main --release -o /some/folder/blood-play
../tools/linux/install-bf2-blood /some/folder/blood-play /path/to/server
```

`/path/to/server` is a server folder ready for Gaza with bots: `bf2`, `libaidll.so` and `libdice_py.so` of the
`linux-x64` build with `BF2_BLOOD_BRIDGE` on, beside the server's game data. No game file is part of this repository.

| Key | |
|---|---|
| W A S D, Shift, Space | walk, sprint, jump |
| Ctrl or C, Z | crouch, lie down |
| Mouse, left and right button | look, fire, aim (press again to stop aiming) |
| R, E, G, K | reload, use, drop the kit, give up |
| 1 to 9, wheel | weapon; the number of the weapon in hand changes its rate of fire |
| Esc | free the mouse, or on the spawn screen ask whether to quit; then Enter quits, and Esc goes back |
| F11 | full screen |

Each side has 8 bots, as in the C++ client. `bf2-blood` writes the match's settings at every start, to
`mods/pr/settings/blood-match.con` in the server folder. The bots spawn once you have. The launcher's server and
settings stay Project Reality; `--mod` changes the client's mod resources, not the server.

On the spawn screen, click a side, a kit and a spawn point, then the button. When the bots hold every flag of your
side there is no spawn point: the screen says so, and you spawn once your side takes one back or you change sides.

## What the client adds to the server's word

- The picture stays one and a half server ticks behind the newest one and moves between ticks by the server's own
  count, so that messages that come unevenly do not show. The mouse turns the picture at once.
- The server does not say what other soldiers carry. All of a side show its rifleman's kit and rifle.
- Other soldiers do not raise their sights, the dead lie down without falling, and bullets in flight are not shown.
- Shots, hits and explosions show the effects that the game's own scripts name: the weapon's for its muzzle, its
  round's for an explosion, and `materialmanagersettings.con` for what a round raises on each kind of ground. The
  server says where rounds land. Their sparks, stones and empty cases are meshes, which are not drawn, and neither are
  the light a flash casts, tracers and the marks that hits leave. A burning vehicle's effects are not started: the
  round played here has no vehicles.
- Weapons have the names their scripts give the game's own display.
- Sounds are each weapon's own, one set of steps, hits and the town. Without a sound device the match is silent. A
  grenade is heard when its pin is pulled and when it is thrown.

## Checks

- `--script --seconds 600 --log --pictures DIR` lets a scripted player choose, walk, aim, fire, reload, throw a grenade,
  die and respawn. It ends with status 1 when a part did not happen. `--help` lists every option.
- `SDL_VIDEO_DRIVER=offscreen` draws without a window, and `ALSOFT_DRIVERS=null` plays without a sound. Without a
  window NVIDIA's driver keeps a list of what was drawn and never empties it, about 1.7 MiB a minute; with a window
  the client's memory stays level.
- `bf2-blood -- OPTIONS` passes options on to this program.
