# archives: game files, zip archives and pictures in Blood

`archives` mounts the zips that a mod's `serverarchives.con` and `clientarchives.con` list, plus a
level's archives in `GameLogic::load` order, and reads files by game path the way
`FileManager` does: archives before loose files, letter case ignored, archives searched in
`FileManager::mountArchive` / `findArchives` / `open` order. It is pure Blood; inflate comes from
`std.compress.deflate`, so packages using it need no C library or FFI grant.

## Lookup order (traced from Code/BF2/IO/File/FileManager.cpp)

- `mountArchive` keys archives by `getFixPath(getLowerCase(mountPath), '/')` and appends them to
  that key's vector (line 505, `push_back`); mounting an archive whose resolved path is already
  mounted at any key is refused. An archive that is missing or cannot be opened answers null, and
  nothing that calls it looks at the answer, so loading goes on. Our `mount` matches all of this. `GameLogic::load` mounts level
  `server.zip`, runs `ServerArchives.con`, then (client) `client.zip` and `ClientArchives.con`;
  `mount_level` follows that order. A level without one of these scripts loads all the same, as
  `OldConsole::run` answers false and `GameLogic::load` does not look.
- Lookup derives the directory from the path and calls `findArchives(dir)`. That scans the
  sorted archive map (`std::map` with `NoCaseStringCompare`) and returns the first key that is a
  prefix of the directory. For that key, `open`/`fileExists`/`readFile`/`getFileInfo` walk the
  archive vector front to back, so the first-mounted archive holding the entry wins.
- If no archive in that vector holds the file, lookup falls back to loose files along the
  search path; it does not try another mount key. Archives therefore always shadow loose files.
- Within one zip, `ZipArchive::readEntries` inserts lowercase names into a map with insert,
  so the first duplicate entry in the central directory wins.

## API

- `archives.open(root)` mounts `root/serverarchives.con` then `root/clientarchives.con`. It
  understands `fileManager.mountArchive`, `fileManager.fileExists -> var`, `if var == n`,
  `else` and `endIf`, so `clientarchives.con`'s shader choice runs as written.
- `a.mount(archive_rel, mount_path)` mounts one more archive at a virtual folder.
- `a.mount_level("Levels/gaza_2", true)` follows the engine: mount `server.zip`, run its
  `ServerArchives.con`, mount `client.zip`, run its `ClientArchives.con`.
- `a.read(path) -> Vec<u8>` returns a file's bytes (`fails { Error }`; missing, damaged or
  cut-off input is an `Error`, never a trap).
- `a.has(path) -> bool` and `a.list_files() -> Vec<str>` (sorted, lowercased game paths).
- `a.texture(path) -> Image` reads `.dds` or `.tga`. `parse_dds(data, path)` handles BC1
  (DXT1), BC2 (DXT3), BC3 (DXT5) and uncompressed 8/16/24/32-bit DDS (RGB or luminance,
  decoded to RGBA8), returning all declared mip levels. `parse_tga(data, path)` handles
  truecolour, greyscale and colour-mapped TGA (including 15-bit colour maps), raw or RLE, any
  origin flag, returning top-down RGBA8. Cut-off payloads and implausible declared dimensions
  fail with an `Error` before allocating decoded pixels. `Image` carries
  `width`, `height`, `format` (`Bc1`, `Bc2`, `Bc3`, `Rgba8`), `mip_offsets` (byte offsets into
  `bytes`) and `bytes`.

`Error` variants: `Io`, `BadZip`, `NotFound`, `BadScript`, `BadTexture`, `Unsupported`.

## Check

```sh
PATH=<blood toolchain>:$PATH blood/pkg/archives/check.sh [game/pr-gaza2]
```

or set `BF2_BLOOD_DATA` to the `game/pr-gaza2` folder. The check:

1. runs the unit tests (`archives_tests.blood`): stored and deflated entries, mixed case, first
   duplicate wins, first mounted archive wins and double mounts are refused, missing scripts and
   missing or damaged archives are passed over, `.con` if/else,
   DDS BC1 with mip levels and 565, TGA
   bottom-up and RLE, cut-off archives and pictures rejected as errors;
2. builds `archives_check.main` outside the repository;
3. runs `oracle.py`, an independent Python reference using `zipfile` and its own DDS/TGA
   readers, over the PR gaza_2 view (mod archives + level archives + loose files, using the
   FileManager order above, archives before loose);
4. compares every file's size and SHA-256 with the Blood manifest;
5. derives the `.dds`/`.tga` set used by gaza_2 (level archives' pictures plus paths referenced
   in the gaza_2 level scripts and meshes that resolve through the mounted view) and compares
   width, height, format, mip offsets and payload bytes with the Python readers;
6. copies a real gaza_2 archive, truncates it and corrupts a compressed byte, and checks that
   Blood reports a clean error for both; an intact copy must read cleanly.

The checker program is built with `blood build archives_check.main -o <tmp>/check` and has modes
`manifest ROOT`, `textures ROOT LIST` and `damage ARCHIVE`.

## Recorded numbers

Run on 2026-12-28 against Project Reality's Gaza data (`game/pr-gaza2/mods/pr`, PR source checkout
with `mods/pr` mounted, `Levels/gaza_2`):

- mounted archives: 25 (serverarchives.con + clientarchives.con, then gaza_2 server.zip,
  objects_server.zip, client.zip, objects_client.zip and their archive scripts)
- visible files: 83,428 (18,543,804,060 bytes); every size and SHA-256 equals the Python oracle
- duplicate paths across archives: 1,065 paths appear in more than one archive; 457 of those
  differ in content. On all 457 the winner changes under the C++ order: the previous "later
  mount wins" picked `content/menu_client.zip`, the C++ first-mounted order picks
  `content/bf2menu_client.zip` (which is byte-identical to the base game's `Menu_client.zip`:
  all 2,279 entries match). Examples:
  - `menu/external/flashmenu/endofround.swf`: `menu_client.zip` 890,034 bytes -> `bf2menu_client.zip` 766,402 bytes
  - `menu/external/flashmenu/images/components/arrowdown.png`: same size, different bytes/name
  - `menu/external/flashmenu/images/credits/1.png`: 36,128 bytes -> 32,896 bytes
- pictures used by gaza_2: 133, all `.dds` (0 `.tga` in that set):
  - bc1 (DXT1): 95
  - bc3 (DXT5): 16
  - uncompressed RGBA8: 22
  - bc2 (DXT3): 0 in this set
- unit tests: 11 passed (`archives_tests.blood`, including cut-off 65536x65536 DDS and
  65535x65535 TGA headers that must fail without allocating, 15-bit colour-mapped TGA and
  luminance DDS)
- damaged archives (`levels/gaza_2/objects_client.zip`): truncated and corrupted copies both
  return `Error.BadZip`; the intact archive reads cleanly.
