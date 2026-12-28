# terrain package checks

Run from this repository with `sh blood/pkg/terrain/check.sh`. It needs the Blood compiler on `PATH`
or in `BLOOD`, and the game folder in `BF2_BLOOD_DATA` (default `~/Games/openbf2-blood/game/pr-gaza2`),
whose level archives supply the height maps and roads; no game file is committed.

The script extracts the gaza_2 raw height maps, material map and road meshes to a temporary folder,
builds `oracle.cpp` and writes 100,000 records `(x, z, client_height_bits, dedicated_height_bits)`.
The oracle copies the client arms of `Physics/Heightmap.cpp` (`getHeightInLocalCoords`) and
`Physics/HeightmapCluster.cpp` (`getHeightInWorldCoords`, `isInsideHeightmapCluster`,
`getHeightmapInWorldCoords`); the second height value evaluates the Linux dedicated (`DEDICATED=1`)
long-double formula only to measure the difference.

Recorded on 2026-12-28 with the hand-over data:

- 100,000 points (1,225 edge/tile-border points plus 98,775 deterministic interior points):
  Blood `height(x, z)` equals the client C++ float result bit for bit at 100,000/100,000 points
  (0 differing bits, 0 ULP).
- Linux dedicated arm (x87 extended intermediates, narrowed to f32): differs at 1,217/100,000
  points, by at most 1 ULP (max absolute 3.8e-6), because it rounds once after extended-precision
  blending instead of rounding each f32 operation.
- Tiles: 16 primary patches (`tx00x00`..`tx03x03`, 129x129 vertices each) plus 8 surrounding
  tiles (`tx_s0`..`tx_s7`, 257x257 vertices each). Primary patches share exact edge positions;
  surrounding neighbours share exact boundary x/z coordinates; the areas sum to 3072x3072 m.
- Cut-off input: a truncated height map, truncated material map, truncated 8-bit map, and a
  truncated compiled road mesh all fail `std.Malformed`. A road index at or past the vertex
  count, a road header claiming a huge vertex count with short input, and a NaN coordinate to
  `height`/`height_local` are also refused without trapping (the NaN query returns 0). The
  full `roads/m1_compiled.mesh` parses to 665 vertices, 2,958 indices and 4 chunks.
- `blood check` passes; `blood test` picks 7 tests: 4 pass and the 3 needing
  `BF2_TERRAIN_DATA`/`BF2_TERRAIN_EXPECTED` report as skipped when those variables are unset.
