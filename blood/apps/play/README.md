# blood-play

Plays a Project Reality map, Gaza unless you name another, against 16 bots. The client is written in Blood. The server and its bots are this
repository's C++ dedicated server; the two talk over a local socket (`Code/BloodBridge/README.md`).

`tools/linux/bf2-blood` starts both together, full screen or with `--window` in a window, and closing the window ends
both. To install it for the current user, with an app menu entry named "Project Reality in Blood":

```sh
cd blood
blood build play.main --release -o /some/folder/blood-play
../tools/linux/install-bf2-blood /some/folder/blood-play /path/to/server
```

The new version takes the place of the one before in one step, and that one stays in `last-good/blood-client`.

`/path/to/server` is a server folder ready for Project Reality with bots: `bf2`, `libaidll.so` and `libdice_py.so` of the
`linux-x64` build with `BF2_BLOOD_BRIDGE` on, beside the server's game data. No game file is part of this repository.

## Maps

```sh
bf2-blood              # Gaza
bf2-blood muttrah      # the start of a map's folder name is enough
bf2-blood --maps       # the maps it can start
```

A map can be played when its folder is in both `mods/pr/levels` folders, the server's (letters of folder and file names
in lower case) and the client's `game/pr-gaza2`, and when it has a co-operative layer. The command starts the smallest
such layer. The teams, their kits, the flags, the map picture and how far you see come from the map's own files.

- Project Reality gives some maps other teams for co-operative play, through a server script this server does not run.
  The match has the teams of the map's ordinary round: on Muttrah City, the MEC against the US.
- Vehicles stand where the map puts them, and you cannot use them. One that a bot drives off is still shown at its
  first place. In 150 seconds of a Muttrah City round no bot drove one.
- On some maps one side starts far from the fight, such as the US on its ship off Muttrah City. Take the other side
  to be in it at once.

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
`mods/pr/settings/blood-match.con` in the server folder. The map and layer go to `blood-match-maps.con` beside it. The
bots spawn once you have.

On the spawn screen, click a side, a kit and a spawn point, then the button. When the bots hold every flag of your
side there is no spawn point: the screen says so, and you spawn once your side takes one back or you change sides.

## What the client adds to the server's word

- The picture stays one and a half server ticks behind the newest one and moves between ticks by the server's own
  count, so that messages that come unevenly do not show. The mouse turns the picture at once.
- Each soldier wears the part of his kit's mesh and holds the weapon that the server says, raises his sights when he
  aims, and bends with his view. His spine does not twist and his head does not look around: the server does not say how
  far his body is turned away from his view.
- The dead lie down without falling.
- Shots, hits and explosions show the effects that the game's own scripts name: the weapon's for its muzzle, its
  round's for an explosion, and `materialmanagersettings.con` for what a round raises on each kind of ground. The
  server says where rounds land, and the marks of hits lie there for 20 seconds. Tracers fly from the muzzle as often
  as the round's script says, and empty cases fall. The light a flash casts is not drawn. A burning vehicle's effects
  are not started, because the server's messages do not say that one burns.
- Each flag has its side's symbol and its distance over the pole, as far as 1,200 metres. Flags that can never change
  sides have a symbol of their own in the C++ client, and the server's messages do not say which those are.
- Weapons have the names their scripts give the game's own display.
- Sounds are each weapon's own, one set of steps, hits and the town. Without a sound device the match is silent. A
  grenade is heard when its pin is pulled and when it is thrown.

## Checks

- `tools/linux/check-bf2-blood` checks which map the command starts, and that an install keeps the version before it.
  It needs no game files and takes about a second.
- `--script --seconds 600 --log --pictures DIR` lets a scripted player choose, walk, aim, fire, reload, throw a grenade,
  die and respawn. He then walks where soldiers have walked until he stands near an enemy, and holds his fire until a
  bot shoots him; the log names the bot, its weapon and the distance. It ends with status 1 when a part did not happen.
  `--help` lists every option.
- `SDL_VIDEO_DRIVER=offscreen` draws without a window, and `ALSOFT_DRIVERS=null` plays without a sound. Without a
  window NVIDIA's driver keeps a list of what was drawn and never empties it, about 1.7 MiB a minute; with a window
  the client's memory stays level.
- `bf2-blood -- OPTIONS` passes options on to this program.
