# Progress

Updated December 29, 2026.

## The goal

The port covers OpenBF2's **client** only. First it is rewritten in Blood, then it is made faster.
The server and the bots stay in C++.

## What you can play

On Linux x86-64, with your own game files. Checked on December 29. What merged since may have added
to it.

- Project Reality maps on foot against 16 bots. Gaza unless you name another.
- Pick a side, a kit and a spawn point.
- Walk, sprint, jump, crouch and lie down.
- Fire, aim, reload and throw a grenade. Die and respawn.
- Health, ammunition, the map and the round's result on screen.
- Weapon sounds, footsteps, hits and the town.
- Shots, hits and explosions with the game's own effects.

Not yet, on December 29:

- Other soldiers with their own kit and weapon. Merged since this check.
- Tracers, sparks, empty cases and hit marks.
- Grass, bushes and rubble.
- Using vehicles. They stand where the map puts them.
- The game's menus.

[How to build, start and play it](blood/apps/play/README.md)

## How much of the client is in Blood

OpenBF2's client is 362,390 lines of C++. The Blood code follows files that hold 100,414 of them:
**28 percent**. A file counts in full even when only part of it is followed, so the true share is
lower. Some of this code is not used by the game yet. An area at 100 percent is not finished.

| Area of the client | C++ lines | In Blood |
|---|---:|---:|
| Soldiers and their movements | 9,945 | 100% |
| Files, archives and scripts | 6,630 | 95% |
| Ground, buildings and objects | 23,344 | 93% |
| Plants | 6,923 | 77% |
| Sound | 8,696 | 66% |
| Your own soldier | 28,237 | 57% |
| Objects, templates, events and maths | 22,852 | 46% |
| Weapons and shots | 22,659 | 25% |
| Text and name tags | 5,395 | 19% |
| Network | 27,998 | 19% |
| Vehicles | 18,863 | 14% |
| Light, water, weather, picture effects | 15,049 | 12% |
| Smoke, sparks, tracers, marks | 25,443 | 7% |
| Menus and display | 60,330 | 7% |
| Flash menus | 43,245 | 6% |
| Players, squads and the round | 19,034 | 0% |
| Start, loop, settings and profiles | 9,639 | 0% |
| Hits, wrecks, kits and supplies | 5,728 | 0% |
| Battle recordings | 2,380 | 0% |

Counted on December 29, 2026. The files followed are those listed in the plan of December 29, plus each file the
Blood code has named since.

## What merged

### December 29

- End the sea where the land has no height map.
- Let only moving objects stop a climber or keep one on a ladder.
- Climb ladders exactly as the C++ client does.
- Touch things in the engine's order and push other soldiers.
- The C++ client can record what it does, tick by tick, so the two clients can be compared.
- Code for bullets, grenades and rockets: launch, flight, bounce, follow and blast. The game does not use it yet.
- More of the Blood client's own game world: object classes, script settings and player order. The game does not use it yet.
- The client's half of the game's network protocol, in Blood. The game does not use it yet.
- Code that draws the level's bushes, rubble and stones. The game's launcher does not show them yet.
- A program that steps the Blood client through a recorded session, to compare it with the C++ one. Much of it is not built yet.
- The start of the Blood client's own game world. The game does not use it yet.
- A format for recording what the C++ client does, so the two clients can be compared.
- Code that draws the level's grass and small plants. The game's launcher does not show them yet.
- The start of a Blood player for the game's Flash menus. The game does not use it yet.
- The start of the game's menus and on-screen display in Blood. The game does not use it yet.
- Each soldier is shown with their own kit, weapon and aim.
- Code for engine, wheel, footstep, voice, music and echo sounds, not used by the game when it merged.
- You can name another Project Reality map to play, with its own teams, kits and flags.
- More maps load, and the server no longer stops on vehicles with many seats.
- Code for text in many languages and for name tags, not used by the game when it merged.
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

Merged code is not always used by the game yet.

## Being built on December 29

- Build the Blood world: objects, ids, events and ticks.
- Read profiles, key bindings, options and the map list.
- Draw smoke, sparks, tracers, cases and hit marks.
- Write the check that says the client is complete.
- Fire every weapon.
- Fly every bullet, grenade and rocket.
- Read every object script into templates.
- Show damage, wrecks, kits and supplies.
- Add recoil, spread, zoom and lock-on.
- Follow every game camera.
- Keep players, teams, squads and scores.
- Run the script language of the Flash menus.
- Follow the round, flags, spawning and tickets.
- Offer the menus player, options and video functions.
- Receive soldiers, kits, weapons and simple objects.
- Receive vehicles, projectiles, flags and cameras.
- Read and write every game event.
- Join, load, spawn, leave and reconnect.
- Offer the menus the settings for your own match.
- Draw the map, zoom and compass.
- Add lists, fields, sliders and buttons.
- Offer the menus map, kit and display functions.
- Answer the menus from the game.
- Draw Flash text and pictures on the screen.
- Build every display element from its script.
- Count ammunition, health and vehicle figures.
- Name and fill the display's variables.
- Run the display manager and its events.
- Draw the display's quads, pictures and videos.
- Draw water.
- Add commander views, marks and triggers.
- Add squad, commander and radio screens.
- Draw moving shadows and nearby lights.

## What comes next

In the order they are to start.

1. Move wheels, tracks and springs.
2. Draw vehicles with turning wheels and turrets.
3. Make a place in the played client for every package.
4. Add engines, gears, turrets and seats.
5. Follow the menus' own flow and loading screen.
6. List local servers and saved addresses.
7. Match the remaining picture effects.
8. Match sky, horizon and ground light.
9. Draw rain and lightning.
10. Collect the map's markers.

<details>
<summary>The other 24 parts</summary>

11. Add score, chat, votes and messages.
12. Choose voice messages and end-of-round tables.
13. Fill the properties of soldiers, kits, seats and vehicles.
14. Read and play battle recordings.
15. Add ropes, parachutes and swimming.
16. Connect all game sounds.
17. Show the game's own display, text and name tags while playing.
18. Join what is merged, first time: ground, light and weather.
19. Join the Blood world, own soldier and weapons.
20. Start, choose a map and quit from the menus.
21. Play over the real network code and drop the bridge.
22. Let the dead fall as the C++ client does.
23. Move wings, rotors and floats.
24. Ride every kind of vehicle in the played client.
25. Run ten maps.
26. Fix what the full comparison shows.
27. Install the complete client.
28. Measure the finished client.
29. Remove the slow frames.
30. Speed up one tick.
31. Shorten loading.
32. Lower the memory use.
33. Remove unused code.
34. Report the final figures.

</details>
