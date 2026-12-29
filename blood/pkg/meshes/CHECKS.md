# meshes checks

`blood test` from `blood/` runs fifteen synthetic tests on small files built inside
`meshes_tests.blood`: static v11, static legacy v4/v9, static version 2 rejected, bundled v10
(and legacy v8), bundled v4, truncated prefixes of a static v11 and a bundled v10 file, and
malformed draw ranges (out-of-range first index, index count and vertex start), a bundled
vertex-count total that overflows u32, and one-float POSITION attributes in static and
bundled files. Every damaged file must fail the parse.

`tools/check_meshes.py` builds `check.blood` and a C++ oracle, runs both over the gaza_2 corpus,
and compares them. `blood/checks/parts/meshes.py` runs the same comparison as the `meshes` part of
`blood/checks/parity.py`. The oracle compiles the repository's own loader sources
(`MeshTemplate.cpp`, `StaticMeshTemplate.cpp`, `StaticMeshMaterial.cpp`,
`StaticMeshStateManager.cpp`, `BundledMeshTemplate.cpp`, `BundledMeshMaterial.cpp`,
`BundledMeshStateManager.cpp`) with `tools/oracle.cpp` supplying the renderer, texture, buffer and
stream seams. The buffer seams keep what the loader writes into them.

```
python3 blood/pkg/meshes/tools/check_meshes.py --game ~/Games/openbf2-blood/game/pr-gaza2
# or over an already extracted directory with static/ and bundled/:
python3 blood/pkg/meshes/tools/check_meshes.py --data <dir>
# or as part of the parity table:
cd blood/checks && python3 parity.py --only meshes
```

Compared per file, with no tolerance:

- version, vertex and index counts, stride, primitive type, trailer word, mesh bounds;
- the attribute list, with each attribute's place in the float row;
- geometry, lod and draw counts, lod bounds, static lod vertex/primitive counts, bundled part counts;
- per draw: alpha mode, two_sided, alpha_test, index and vertex ranges, shader name and texture names
  in slot order; for static meshes also shader combo, u4, u5u6 and draw bounds;
- every decoded vertex float, bit for bit, and every index.

two_sided and alpha_test are read from the material parameter block after the loader's own
`finalizeMaterials` (cull mode 1, alpha test enabled). The C++ loader never decodes vertex
attributes, the GPU does, so the oracle decodes the bytes the loader put in its vertex buffer by the
D3D9 declaration-type definitions. The buffer is filled by `MeshTemplate`'s upload steps, not the
static and bundled overrides, which repack the vertices.

The run of 2026-12-29 (Blood 0.0.25, g++ -O2) covered 259 static and 2,202 bundled meshes:
525,773,748 vertex floats and 79,870,482 indices. Every compared value is equal. Bundled material
kinds 1 and 2 report `alpha_test: true`, as the loader turns alpha test on for both (kind 1 with
reference 0 alongside blending).

gaza_2 does not exercise these, so agreement there proves nothing about them: attribute types other
than FLOAT2, FLOAT3 and D3DCOLOR; static alpha mode 1; versions the corpus lacks. By reading the code, one
of them differs: the reader divides UDEC3 (type 13) by 1023, and D3D9 defines UDEC3 as
unnormalised.

`checks/gaza_2.json` is the record of that run, written with `--out`: the counts, each differing
field with an example, and the first twenty differing meshes.

Deliberate damage: the parity part rebuilds the reader with the third FLOAT3 component taken from
the second, and all 2,461 meshes then differ. Cutting `xp2_oiltruck_01_box.staticmesh` (static v11)
to its first 300 bytes makes `check.blood` print `ERR` and `errors=1`; both unit tests that cut every prefix
of a valid file also fail the parse.

What the corpus run also showed about gaza_2 itself: `staticobjects.con` has 272 unique
`Object.create` templates (2232 placements); 268 are static meshes sharing 259 files, 1 is a bundled
mesh (`barrel_yellow`), 2 (`ambstat_Fire_roadblock`, `ambstat_OnlySmoke`) reference no geometry, and
1 (`fishing_hut_pole_nl`) names a `.staticmesh` that is absent from the PR gaza_2 archives.

Draw fields follow the loader: static shader names are lowercased and an unmatched `BaseNDetail` name is rewritten to `basenbase` (Skin them), matching `staticMeshDecodeShaderCombo`; static `two_sided` stays false because the loader leaves cull mode at 3, and static `alpha_test` is set for alpha modes 1 and 2; bundled material kinds 1 and 2 are reported alpha-tested and kind 1 two-sided, and version < 5 derives kind 1 for material index 1; the scene shader keeps the cutout off for bundled kind 1 (`cuts_out` in `assets.blood`) because the loader pairs its alpha test with blending.

What the checks do not cover: the bundled lod vertex, index and primitive totals (the loader stores
none); texture bytes and DDS formats (only resolved name strings);
the render state merge `StaticMeshMaterial::mergeMaterials` (draws are the file's materials as
loaded); shader combo flags beyond the 16-entry table recovered from the binary; and renderer
LOD-skip settings (taken as zero, so all stored LODs are returned).
