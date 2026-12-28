# meshes checks

`blood test` from `blood/` runs fifteen synthetic tests on small files built inside
`meshes_tests.blood`: static v11, static legacy v4/v9, static version 2 rejected, bundled v10
(and legacy v8), bundled v4, truncated prefixes of a static v11 and a bundled v10 file, and
malformed draw ranges (out-of-range first index, index count and vertex start), a bundled
vertex-count total that overflows u32, and one-float POSITION attributes in static and
bundled files. Every damaged file must fail the parse.

`tools/check_meshes.py` builds `check.blood` and a C++ oracle, runs both over the gaza_2 corpus,
and compares the output. The oracle compiles the repository's own loader sources
(`MeshTemplate.cpp`, `StaticMeshTemplate.cpp`, `StaticMeshMaterial.cpp`,
`StaticMeshStateManager.cpp`, `BundledMeshTemplate.cpp`, `BundledMeshMaterial.cpp`,
`BundledMeshStateManager.cpp`) with `tools/oracle.cpp` supplying stubbed renderer, texture and
stream seams; it prints the loaded template fields and materials.

```
python3 blood/pkg/meshes/tools/check_meshes.py --game ~/Games/openbf2-blood
# or over an already extracted directory with static/ and bundled/:
python3 blood/pkg/meshes/tools/check_meshes.py --data <dir>
```

The recorded run is `checks/gaza_2.json`, taken with Blood 0.0.25 and g++ (C++14) on the
hand-over `game/pr-gaza2` data:

- gaza_2 level: `staticobjects.con` has 272 unique `Object.create` templates (2232 placements).
- 268 templates are `GeometryTemplate.create StaticMesh` and share 259 unique `.staticmesh`
  files: all 259 open with 0 errors. Versions met: v4 (12 files), v10 (1), v11 (246).
  Every index of all 2,642,376 material indices is inside its draw's vertex range
  (bad_indices 0, bad_ranges 0).
- 1 template is `GeometryTemplate.create BundledMesh` (`barrel_yellow`).
- 2 templates (`ambstat_Fire_roadblock`, `ambstat_OnlySmoke`) reference no geometry at all
  (effect templates, not mesh templates).
- 1 template (`fishing_hut_pole_nl`) declares a StaticMesh whose `.staticmesh` file is absent
  from the PR gaza_2 archives; no file exists to open.
- All 2,202 unique `.bundledmesh` files in the pr-gaza2 content and gaza_2 archives open with
  0 errors. Versions met: v6 (238 files), v10 (1,964). Every index of all 64,369,596
  material indices is inside its draw's vertex range (bad_indices 0, bad_ranges 0).
- Total compared against the C++ loader: 2,461 files (259 static + 2,202 bundled), all fields
  equal: version, vertex/index counts, stride, primitive type, mesh and lod bounds, attribute
  list, geometry/lod counts, part counts, and every draw's alpha mode, vertex/index start,
  primitive/vertex count, shader name, shader combo, u4/u5 and texture names. Mismatches: 0.
- Deliberately damaged input: cutting `flaresprite.staticmesh` (static v11) to its first 300
  bytes makes the check print `ERR` and `SUMMARY files=1 errors=1`; both unit tests that cut
  every prefix of a valid file also fail the parse.

Draw fields follow the loader: static shader names are lowercased and an unmatched `BaseNDetail` name is rewritten to `basenbase` (Skin them), matching `staticMeshDecodeShaderCombo`; static `two_sided` stays false because the loader leaves cull mode at 3, and static `alpha_test` is set for alpha modes 1 and 2; bundled material kind 1 is reported two-sided and kind 2 alpha-tested, and version < 5 derives kind 1 for material index 1.

What the checks do not cover: texture bytes and DDS formats (only resolved name strings);
the render state merge `StaticMeshMaterial::mergeMaterials` (draws are the file's materials as
loaded); shader combo flags beyond the 16-entry table recovered from the binary; and renderer
LOD-skip settings (taken as zero, so all stored LODs are returned).
