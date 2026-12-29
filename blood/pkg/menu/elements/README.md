# Game HUD display elements

The Bf2 game display layer on top of the BF-80 Blood toolkit: the nodes, effects and
`Bf2HudBuilder` script commands used by display scripts under `hud/hudsetup/`.

- `game_core.blood`: node graph, update, paint, transform layout, bars, cull fades, tiles,
  transform lists and draw record emission.
- `game_draw.blood`: effect colour/blend/fade/move application, `Bf2Style` left/right/centre
  text layout with shadow and section-sign highlight, and list placeholder draws.
- `game_builder.blood`: `GKind`/`GEffectKind` creation and the `hudBuilder.*` /
  `hudItems.*` script command dispatch.
- `game_main.blood`: `menu.main` game runner writing the TSV draw records.
- `check/oracle.cpp`: compiles the real `Code/BF2/Menu/Bf2*.cpp` game nodes and
  `External/BFMeme` toolkit under an oracle `System`, builds the same script graph and writes
  the same TSV records.
- `check/compare.py`: runs the Project Reality display scripts, the update-step script and a
  made-up stress script through both sides, requires zero differences, then damages one
  written function at a time and requires each damaged copy to be caught.

Run the comparison from the repository root through the heavy job launcher used for this
tree, keeping the Blood compiler cache outside the repository (a `tmpfs` path avoids the
small-job disk write cap). Use a work directory outside the working copy:

```sh
heavy small 240 env BLOOD=/path/to/blood XDG_CACHE_HOME=/tmp/bf2-blood-cache \
  python3 blood/pkg/menu/elements/check/compare.py --work /tmp/bf2-menu-elements-work
```

The oracle uses placeholder picture nodes for nodes owned by other pieces of the HUD
(button, compass, list, slider, marker, selection, occupied, edit, map, minimap); the Blood
builder mirrors the same placeholders. All nodes in `game_core.blood` and effects in
`game_draw.blood` are compared against the real C++ sources listed in
`check/compare.py`'s `GAME_SOURCES`.
