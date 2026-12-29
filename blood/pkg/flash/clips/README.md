# The movie clips' script side

`flash.clips` supplies the script-facing behavior of `gameswf_impl.cpp` lines ~3009–6190 on top
of `flash`'s `MoviePlayer` and `flash.script`'s machine. The menus call it through `Host` and
`clip_side`.

## Parts

- `types.blood`: `Host`, `Extra`, `Bind`, `Drag`, clip objects and character instances, display
  list access, world matrices/cxforms, nested bounds, `clip_width`/`clip_height`.
- `props.blood`: built-in clip properties (`_x`, `_y`, `_xscale`, `_yscale`, `_rotation`, `_alpha`,
  `_visible`, `_name`, `_target`, `_parent`, `_width`, `_height`, `_currentframe`, `_totalframes`,
  `_level`, `_root`) and mouse coordinate conversion.
- `timeline.blood`: display list insertion, frame tag execution, pending gotos and labels,
  `gotoAndPlay`/`gotoAndStop`, attach/replace/remove, drag updates, advance loop and frame events.
- `builtins.blood`: movie clip builtins (`play`, `stop`, `nextFrame`, `getNextHighestDepth`,
  `attachMovie`, `createEmptyMovieClip`, `duplicateMovieClip`, `removeMovieClip`, `startDrag`,
  `stopDrag`, `setMask`) and drawing calls (`lineStyle`, `moveTo`, `lineTo`, `beginFill`,
  `beginGradientFill`, `endFill`, `loadMovie`).
- `events.blood`: clip handler dispatch and mouse events.
- `side.blood`: `install(mut m)` registers `clip_side` on a `flash.script.Machine<Host>`;
  `clip_side` maps `ClipCall` variants onto the player.

## Using it

```blood
let host = flash.clips.new_host(move movie_def)
let m = flash.script.new_machine(host, answer)
flash.clips.install(mut m)
flash.clips.advance(mut m, delta_seconds)
let draw_cmds = flash.player_display(mut m.host.player)
```

Character state lives in `m.host.player`; script-side fields (`mask`, `mask_only`, drag,
handlers, next depth, tab index, canvas) live in `m.host.extras`.

## Validation

`tools/clips_oracle.cpp` mirrors the same command language on the C++ gameswf classes.
Build it from the repository root with:

```sh
g++ -std=c++14 -O0 -ftrivial-auto-var-init=zero -fpermissive -w -DNDEBUG \
  -D_stricmp=strcasecmp -D_snprintf=snprintf -DDEDICATED=0 \
  -include Code/BF2/Core/BuildConfig.h -include Code/BF2/Platform/X87Compat.h \
  -ICode/BF2/External -ICode/BF2/External/gameswf -ICode/BF2 -ICode/BF2/Platform \
  blood/pkg/flash/clips/tools/clips_oracle.cpp \
  Code/BF2/External/base/*.cpp Code/BF2/External/gameswf/*.cpp \
  -lexpat -o /tmp/clips_oracle
```

`-ftrivial-auto-var-init=zero` is needed because the shipped
`button_character_definition::get_bound_copy` leaves its bound accumulator uninitialized.

Run the movie comparison and the damaged-copy check:

```sh
blood build flash.clips.main -o /tmp/clips_tool
python3 blood/pkg/flash/clips/tools/check_clips.py \
  --oracle /tmp/clips_oracle --blood-bin /tmp/clips_tool --work /tmp/clips-check
python3 blood/pkg/flash/clips/tools/check_damage.py \
  --oracle /tmp/clips_oracle --blood-src blood --work /tmp/damage --cache /tmp/damage-cache
blood test pkg/flash/clips/clips_tests.blood
```

`check_clips.py` compares the seven shipped menu movies (action tags stripped) for 20 frames
each and a made-up call script on `endOfRound.swf`. `check_damage.py` damages each function in
turn and verifies the comparison or the tests catch it.
