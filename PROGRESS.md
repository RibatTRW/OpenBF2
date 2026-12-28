# Progress

Updated December 29, 2026.

## The goal

The port covers OpenBF2's **client** only. First it is rewritten in Blood, then it is made faster.
The server and the bots stay in C++.

## What you can play now

On Linux x86-64, with your own game files:

- Project Reality maps on foot against 16 bots. Gaza unless you name another.
- Pick a side, a kit and a spawn point.
- Walk, sprint, jump, crouch and lie down.
- Fire, aim, reload and throw a grenade. Die and respawn.
- Health, ammunition, the map and the round's result on screen.
- Weapon sounds, footsteps, hits and the town.
- Shots, hits and explosions with the game's own effects.

Not yet:

- Other soldiers with their own kit and weapon.
- Tracers, sparks, empty cases and hit marks.
- Grass, bushes and rubble.
- Using vehicles. They stand where the map puts them.
- The game's menus.

[How to build, start and play it](blood/apps/play/README.md)

## How much of the client is in Blood

OpenBF2's client is 362,373 lines of C++. The Blood code follows files that hold 47,376 of them:
**13 percent**. A file counts in full even when only part of it is followed, so the true share is
lower. An area at 100 percent is not finished.

| Area of the client | C++ lines | In Blood |
|---|---:|---:|
| Soldiers and their movements | 9,945 | 100% |
| Ground, buildings and objects | 23,342 | 93% |
| Files, archives and scripts | 6,630 | 84% |
| Your own soldier | 28,237 | 29% |
| Light, water, weather, picture effects | 15,049 | 12% |
| Menus and display | 60,328 | 0% |
| Flash menus | 43,245 | 0% |
| Network | 27,993 | 0% |
| Smoke, sparks, tracers, marks | 25,441 | 0% |
| Objects, templates, events and maths | 22,852 | 0% |
| Weapons and shots | 22,659 | 0% |
| Players, squads and the round | 19,034 | 0% |
| Vehicles | 18,863 | 0% |
| Start, loop, settings and profiles | 9,635 | 0% |
| Sound | 8,694 | 0% |
| Plants | 6,923 | 0% |
| Hits, wrecks, kits and supplies | 5,728 | 0% |
| Text and name tags | 5,395 | 0% |
| Battle recordings | 2,380 | 0% |

Some things you can already play, such as firing a weapon, show 0 percent. For now the C++ server
does that work, or the Blood client does it its own way.

Counted on December 29, before the text, name tag and new sound code below was merged, so those
rows will rise at the next count.

## What merged

### December 29

- Code for engine, wheel, footstep, voice, music and echo sounds. The game does not play these yet.
- You can name another Project Reality map to play, with its own teams, kits and flags.
- Code for text in many languages and for name tags. The game does not show name tags yet.
- More maps load, and the server no longer stops on vehicles with many seats.
- Some see-through parts of models are cut out the way the C++ client does it.
- Tests use made-up scripts and values instead of lines from the game's files.
- Shots, hits and explosions are drawn. Weapons show the game's own names.
- Fixes from B2BF for squads, the console and commander requests.
- The smoke and fire of a level's roadblocks.
- The red dot in the sights that have one.
- The round's winner is named. Kits load before the first spawn.
- Both sides stay in the match, and faults found in playtesting are fixed.
- Damaged game files are rejected instead of crashing the client.
- Playing Gaza against bots in the Blood client, full screen, with sound.
- A check that compares the Blood client with the C++ one.

### December 28

- The Blood client draws Gaza: ground, buildings, sky and moving soldiers.
- A soldier walks over Gaza the way the server moves one.
- The Blood client talks to the C++ server on the same computer.
- Blood readers for the game's archives, pictures, models and scripts.
- Blood packages for the window, the sound and the spawn screen.

## Being built now

- The game world in Blood: objects, events and ticks.
- Each soldier with their own kit, weapon and aim.
- Grass, bushes, rubble and stones.
- Smoke, sparks, tracers, empty cases and hit marks.
- The game's Flash menus and display tools.
- The game's own network messages.
- Profiles, key bindings, options and the map list.
- A recording of the C++ client's play, to compare against.
- A move to the newest Blood release.
- A check whether the finished client can run in a browser.

## What comes next

- Weapons, hits, players, squads and the round.
- Riding vehicles, from jeeps to helicopters and boats.
- Water, weather and light.
- The game's own display, map, squad, score and chat screens, and its menus.
- Playing over the game's own network code, without today's local bridge to the server.
- A full side-by-side comparison with the C++ client.
- Then speed: slow frames, loading and memory.
