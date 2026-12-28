# archives: game files, zip archives and pictures in Blood

`archives` mounts the zips that a mod's `serverarchives.con` and `clientarchives.con` list, plus a
level's archives in `GameLogic::load` order, and reads files by game path the way
`FileManager` does: archives before loose files, letter case ignored, later mounts winning. It is
pure Blood; inflate comes from `std.compress.deflate`, so packages using it need no C library or
FFI grant.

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
  (DXT1), BC2 (DXT3), BC3 (DXT5) and uncompressed 8/16/24/32-bit DDS (decoded to RGBA8),
  returning all declared mip levels. `parse_tga(data, path)` handles truecolour, greyscale and
  colour-mapped TGA, raw or RLE, any origin flag, returning top-down RGBA8. `Image` carries
  `width`, `height`, `format` (`Bc1`, `Bc2`, `Bc3`, `Rgba8`), `mip_offsets` (byte offsets into
  `bytes`) and `bytes`.

`Error` variants: `Io`, `BadZip`, `NotFound`, `BadScript`, `BadTexture`, `Unsupported`.

## Check

```sh
PATH=<blood toolchain>:$PATH blood/pkg/archives/check.sh [game/pr-gaza2]
```

or set `BF2_BLOOD_DATA` to the `game/pr-gaza2` folder. The check:

1. runs the unit tests (`archives_tests.blood`): stored and deflated entries, mixed case, first
   duplicate wins, later mount wins, `.con` if/else, DDS BC1 with mip levels and 565, TGA
   bottom-up and RLE, cut-off archives and pictures rejected as errors;
2. builds `archives.main` outside the repository;
3. runs `oracle.py`, an independent Python reference using `zipfile` and its own DDS/TGA
   readers, over the PR gaza_2 view (mod archives + level archives + loose files, later mounts
   winning, archives before loose);
4. compares every file's size and SHA-256 with the Blood manifest;
5. derives the `.dds`/`.tga` set used by gaza_2 (level archives' pictures plus paths referenced
   in the gaza_2 level scripts and meshes that resolve through the mounted view) and compares
   width, height, format, mip offsets and payload bytes with the Python readers;
6. copies a real gaza_2 archive, truncates it and corrupts a compressed byte, and checks that
   Blood reports a clean error for both; an intact copy must read cleanly.

The checker program is built with `blood build archives.main -o <tmp>/check` and has modes
`manifest ROOT`, `textures ROOT LIST` and `damage ARCHIVE`.

## Recorded numbers

Run on 2026-12-28 against Project Reality's Gaza data (`game/pr-gaza2/mods/pr`, PR source checkout
with `mods/pr` mounted, `Levels/gaza_2`):

- mounted archives: 24 (serverarchives.con + clientarchives.con, then gaza_2 server.zip,
  objects_server.zip, client.zip, objects_client.zip and their archive scripts)
- visible files: 83,428 (18,540,776,749 bytes); every size and SHA-256 equals the Python oracle
- pictures used by gaza_2: 133, all `.dds` (0 `.tga` in that set):
  - bc1 (DXT1): 95
  - bc3 (DXT5): 16
  - uncompressed RGBA8: 22
  - bc2 (DXT3): 0 in this set
- unit tests: 5 passed (`archives_tests.blood`)
- damaged archives (`levels/gaza_2/objects_client.zip`): truncated and corrupted copies both
  return `Error.BadZip`; the intact archive reads cleanly.
