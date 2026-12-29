# `blood/pkg/flash`

Blood implementation of the Battlefield 2 / Project Reality Flash menu player, following
`Code/BF2/External/gameswf` and `Code/BF2/External/base`.

This package covers the SWF binary format, shapes, tessellation, bitmaps, fonts, text,
buttons, timeline, display list, and masking (`flash-draw`). ActionScript execution
(`DoAction`, `DoInitAction`, `Button2ActionConditions`, `PlaceObject2` clip actions) and
`SwiffHost` bindings belong to `flash-script` (`blood/pkg/flash/script`).

## Inventory of BF2 and Project Reality menu movies

Audited across all 7 shipped SWF files in `bf2menu_client.zip` (5 movies) and Project
Reality's `menu_client.zip` (2 movies):

| Movie | Format | Size (px) | FPS | Frames |
| --- | --- | --- | --- | --- |
| `bf2:External/FlashMenu/Clickdummy/main.swf` | CWS v7 | 800x600 | 12 | 19 |
| `bf2:External/FlashMenu/endOfRound.swf` | FWS v7 | 1024x768 | 30 | 70 |
| `bf2:External/FlashMenu/loadGame.swf` | FWS v7 | 1024x768 | 30 | 1 |
| `bf2:External/FlashMenu/mainMenu.swf` | FWS v7 | 1024x768 | 30 | 320 |
| `bf2:External/FlashMenu/menu.swf` | FWS v7 | 800x600 | 12 | 10 |
| `pr:External/flashmenu/endofround.swf` | FWS v7 | 1024x768 | 30 | 60 |
| `pr:External/flashmenu/mainmenu.swf` | FWS v7 | 1024x768 | 48 | 239 |

### Tags used (implemented)
- `End (0)`, `ShowFrame (1)`, `SetBackgroundColor (9)`, `FrameLabel (43)`, `ExportAssets (56)`
- `DefineShape (2)`, `DefineShape2 (22)`, `DefineShape3 (32)` — solid fills (`0x00`), linear
  gradients (`0x10`), clipped bitmap fills (`0x41`), and nonzero-width line styles
- `DefineBits (6)`, `JPEGTables (8)`, `DefineBitsLossless (20, fmt 5)`, `DefineBitsJPEG2 (21)`,
  `DefineBitsLossless2 (36, fmt 5)` — registered as bitmap characters matching `gameswf`
- `DefineText (11)` — parsed; `display()` is a no-op matching `SwiffPlayer.dll 0x10086B70`
- `DefineEditText (37)` — bounds, flags, font, color, layout, word-wrap, border/background,
  and device-size `text_draw` lines matching `gameswf_text.cpp`
- `DefineFont2 (48)` — glyph shapes, code table, ascent/descent/leading, advances, kerning
- `DefineButton2 (34)` — layer-sorted records and UP/DOWN/OVER state selection
- `DefineSprite (39)`, `PlaceObject2 (26)` (including `clip_depth` masking), `RemoveObject2 (28)`
- `DoAction (12)`, `DoInitAction (59)` — recorded in frame playlists for `flash-script`

### Tags absent from all 7 movies (skipped)
- All SWF sound tags: `DefineSound (14)`, `StartSound (15)`, `DefineButtonSound (17)`,
  `SoundStreamHead (18/45)`, `SoundStreamBlock (19)` — 0 occurrences across all 7 movies
- Legacy SWF1/2 tags: `PlaceObject (4)`, `RemoveObject (5)`, `DefineButton (7)`,
  `DefineButtonCxform (23)`, `DefineFont (10)`, `DefineFontInfo (13/62)`, `DefineText2 (33)`
- Unused features: `DefineMorphShape (46/84)`, `DefineBitsJPEG3 (35)`, `ImportAssets (57/71)`,
  `DefineVideoStream (60)`, `VideoFrame (61)`, radial gradients (`0x12`), paletted/15-bit
  lossless bitmaps (formats 3/4), `trackAsMenu` buttons, HTML/password edit text

## Module layout
- `types.blood` — `Rgba`, `Point`, `Rect`, `Matrix`, `Cxform`, `shape_coord`, `FlashError`
- `stream.blood` — SWF `FWS`/`CWS` header unpacker and bit/byte stream reader
- `tesselate.blood` — trapezoidizer, quadratic Bezier subdivision, and greedy triangle-stripper
- `styles.blood` — fill styles (solid, gradient, bitmap) and line styles
- `shape.blood` — `ShapeDef` parser, mesh-set cache, and draw emission
- `font_text.blood` — `DefineFont2`, `DefineText`, `DefineEditText`, and line layout
- `button.blood` — `DefineButton2` layer-sorted records
- `movie.blood` — `MovieDef`, `SpriteDef`, `DisplayList`, `CharInst`, `MoviePlayer`
- `draw.blood` — `DrawCmd` stream matching `gameswf::render_handler`
- `check.blood` — CLI harness (`flash_check.main` in `blood/apps/flash_check`) for comparing draw commands against `tools/oracle.cpp`
- `flash_tests.blood` — unit tests for all modules and malformed SWF handling
- `tools/oracle.cpp` & `tools/check_flash.py` — C++ `gameswf` oracle and 20-frame parity checker
