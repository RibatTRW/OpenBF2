# hud

The Blood client's on-screen display and spawn screen: crosshair, health, ammunition and spare magazines,
tickets, flags, hit and kill messages, a small map, and a screen to pick a side, a kit and a spawn point.
The client is in Blood; the server and its bots are in C++.

It is a simple display of its own, not a copy of Project Reality's menus.

The package needs no window. It takes what the local bridge sends and returns rectangles, pictures and text
for a program to draw.

## Use it from a program

```
let hud = hud.Hud.new()
let level = hud.Level { team_names: ["Hamas", "IDF"], team_codes: ["hamas", "idf"], half_size: 512.0, folder: "levels/gaza_2" }

// Once a frame:
let choice = hud.update(level, tables, state, connected, controls, size)
let frame = hud.draw(level, tables, state, connected, pictures, size)
```

- `tables` and `state` mirror the bridge's `Tables` and `State` field for field. `connected` is false until
  the first state arrives.
- `level` holds what the bridge does not send: the sides' names, their flag picture folders, half the width
  of the map in metres and the level's game path.
- `controls` holds the pointer, a left click and the keys that went down. `key_for_scancode` turns SDL
  scancodes into keys.
- `choice.kit` and `choice.spawn_point` go into the next input message. On the one update where
  `choice.switch_team` is true, press the switch-team button.
- Draw each widget's items in order: `Fill` and `Picture` as quads, `Text` in an 8x8 font at `scale`.
- `hud.notice(text, color, tick)` adds a message the program learned of by other means.

## Pictures

`wanted_pictures(level)` lists the game paths the display can use. Load what you can and pass those names in
`Pictures`; anything missing is drawn as a plain shape.

For a path under `menu/`, read `own_menu_entry(path)` from `OWN_MENU_ARCHIVE` (Project Reality's
`content/menu_client.zip`) first. The base game's `bf2menu_client.zip` is mounted beside it and wins for a
name both hold. The display uses two such names: `bars/ammobackground.tga`, which differs between the two,
and `flags/icons/minimap/neutral/minimap_cp.tga`, which is the same in both.

## Keys and mouse on the spawn screen

Arrows or WASD move between and along the lists, Tab moves right, 1 to 9 pick the kit or spawn point they stand beside, Enter or Space asks to
spawn or cancels. Every list row, side, scroll row, map marker and the spawn button can be clicked.

## What it cannot know

The bridge sends no kill events and no game status, so:

- The messages say "you are hit", "you were killed", "enemy down", "friendly down" and which flag changed
  hands. They never say who killed whom.
- A round counts as over when a side's tickets reach zero. A round ended by its time limit is not noticed.
- The sides' names are not on the wire; the program passes them in `level`.

## Checks

From `blood/`:

```
blood test pkg/hud
```

19 checks. Six of them build the waiting, choosing, alive, low ammunition, dead and round over states at
1280x720 and 1920x1080, with and without pictures, and require that no widget leaves the screen or overlaps
another, nothing is drawn outside its widget, and no two texts overlap. The others cover the mouse and keys,
messages, warnings, names, picture paths and damaged input (a non-numeric health and position, a flag and a
weapon name that do not exist, a map of size zero). One check damages a good frame and requires the layout
check to report it. The names and positions are those of gaza_2's 16 player co-operative layer.
