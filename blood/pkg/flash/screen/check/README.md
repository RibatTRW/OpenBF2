# Flash screen draw-list comparison

This harness checks the Blood screen renderer (`blood/pkg/flash/screen/{render,font,handler}.blood`)
against the original C++ `SwiffRender.cpp` and `SwiffFont.cpp` at the draw-list boundary.

## Inputs

- The seven retail menu movies (`blood_bf2_External_FlashMenu_{Clickdummy_main,endOfRound,loadGame,mainMenu,menu}.swf`
  and `blood_pr_External_flashmenu_{endofround,mainmenu}.swf`).
- The DIF/DDS font tree extracted from the game at their original relative paths under `fonts/`.
- A tab-separated manifest, one line per font: `key<TAB>atlas relative path<TAB>DIF relative path`.

## Build the C++ oracle

Compile `oracle.cpp` and `oracle_font.cpp` against the repository's `Code/BF2` tree with the
same host-side flags used for the standalone `SwiffRender`/`SwiffFont` compile: C++14,
`-DBF2_IMAGE_RENDDX9=1 -DBF2_NATIVE_X87=1 -DDEDICATED=0 -DBF2_STATIC_PLUGINS`,
`-D_ITERATOR_DEBUG_LEVEL=0`, empty calling-convention macros (`__fastcall`, `__cdecl`,
`__stdcall`, `__thiscall`), `-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks
-ffp-contract=off`, and the include paths `Code/BF2`, `Code/BF2/Platform/Gfx/MacInclude`,
`Code/BF2/Platform/Gfx/Include` and `Code/BF2/Platform/Gfx`. Link the two objects into an
executable named `oracle_f6`.

## Build the Blood checker

```sh
cd blood
blood build flash.screen.check.main -o /path/to/screen_check
```

## Run and compare

`screen_check <movie.swf> <frames> <fonts-manifest.tsv> <trace.txt>` writes the Blood draw list
to stdout and a trace of draw commands to `<trace.txt>`. `oracle_f6 <trace.txt> <fonts-dir>`
replays that trace through the C++ code and writes the C++ draw list to stdout.

```sh
for movie in /path/to/swfs/blood_*.swf; do
  name=$(basename "$movie" .swf)
  screen_check "$movie" 20 /path/to/fonts/manifest.tsv "$name.trace" > "$name.blood"
  oracle_f6 "$name.trace" /path/to/fonts > "$name.oracle"
  diff -u "$name.oracle" "$name.blood"
done
```

The comparison passes when every one of the seven movies has identical lines for 20 frames
(4,775 lines total, zero differences). `screen_check` also runs an internal `self_check` of
the public screen API on every invocation before printing the movie trace; any failed assertion
exits non-zero.
