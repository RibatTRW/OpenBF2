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

OpenBF2's client is 362,373 lines of C++. The Blood code follows files that hold 82,920 of them:
**23 percent**. A file counts in full even when only part of it is followed, so the true share is
lower. Some of this code is not used by the game yet. An area at 100 percent is not finished.

| Area of the client | C++ lines | In Blood |
|---|---:|---:|
| Soldiers and their movements | 9,945 | 100% |
| Ground, buildings and objects | 23,342 | 93% |
| Files, archives and scripts | 6,630 | 84% |
| Sound | 8,694 | 66% |
| Your own soldier | 28,237 | 54% |
| Plants | 6,923 | 40% |
| Objects, templates, events and maths | 22,852 | 33% |
| Text and name tags | 5,395 | 19% |
| Light, water, weather, picture effects | 15,049 | 12% |
| Smoke, sparks, tracers, marks | 25,441 | 7% |
| Menus and display | 60,328 | 7% |
| Weapons and shots | 22,659 | 6% |
| Flash menus | 43,245 | 6% |
| Vehicles | 18,863 | 5% |
| Network | 27,993 | 2% |
| Players, squads and the round | 19,034 | 0% |
| Start, loop, settings and profiles | 9,635 | 0% |
| Hits, wrecks, kits and supplies | 5,728 | 0% |
| Battle recordings | 2,380 | 0% |

Counted on December 29, 2026. The files followed are those listed in the plan of December 29, plus each file the
Blood code has named since.

## What merged

### December 29

- A program that steps the Blood client through a recorded session, to compare it with the C++ one. Much of it is not built yet.
- The start of the Blood client's own game world. The game does not use it yet.
- A format for recording what the C++ client does, so the two clients can be compared.
- The level's undergrowth plants are drawn in the scene viewer, not yet in the game.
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
- Record the C++ client's play as the measure.
- Speak the game's packets in Blood.
- Read profiles, key bindings, options and the map list.
- Draw smoke, sparks, tracers, cases and hit marks.
- Write the check that says the client is complete.
- Move our Blood code to the newest Blood release.
- Fire every weapon.
- Fly every bullet, grenade and rocket.
- Move your own soldier exactly as the C++ client does.
- Read every object script into templates.
- Show damage, wrecks, kits and supplies.
- Add recoil, spread, zoom and lock-on.
- Bounce, stick, follow, pierce and detonate.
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
- Draw moving shadows and nearby lights.

## What comes next

In the order they are to start.

1. Move wheels, tracks and springs.
2. Draw vehicles with turning wheels and turrets.
3. Make a place in the played client for every package.
4. Add engines, gears, turrets and seats.
5. Draw the map, zoom and compass.
6. Follow the menus' own flow and loading screen.
7. List local servers and saved addresses.
8. Match the remaining picture effects.
9. Match sky, horizon and ground light.
10. Draw rain and lightning.

<details>
<summary>The other 26 parts</summary>

11. Collect the map's markers.
12. Add squad, commander and radio screens.
13. Add score, chat, votes and messages.
14. Choose voice messages and end-of-round tables.
15. Fill the properties of soldiers, kits, seats and vehicles.
16. Read and play battle recordings.
17. Add ropes, parachutes and swimming.
18. Connect all game sounds.
19. Show the game's own display, text and name tags while playing.
20. Join what is merged, first time: ground, light and weather.
21. Join the Blood world, own soldier and weapons.
22. Start, choose a map and quit from the menus.
23. Play over the real network code and drop the bridge.
24. Let the dead fall as the C++ client does.
25. Move wings, rotors and floats.
26. Ride every kind of vehicle in the played client.
27. Run ten maps.
28. Fix what the full comparison shows.
29. Install the complete client.
30. Measure the finished client.
31. Remove the slow frames.
32. Speed up one tick.
33. Shorten loading.
34. Lower the memory use.
35. Remove unused code.
36. Report the final figures.

</details>
