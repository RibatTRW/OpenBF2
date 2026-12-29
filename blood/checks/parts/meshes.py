"""gaza_2's meshes: meshes.parse_static and parse_bundled against the C++ loaders in Code/BF2/Geom.

The comparison itself lives with the reader, in pkg/meshes/tools; this part builds both sides and counts.
"""
import shutil
import sys

import common

sys.path.insert(0, str(common.REPO / "blood/pkg/meshes/tools"))
import check_meshes  # noqa: E402
import extract_gaza  # noqa: E402

NAME = "meshes"
# Every gaza_2 vertex has three-float positions, and nothing but the vertex comparison sees this: the
# old-version draw bounds are computed from a separate copy of the positions.
DAMAGE = ("pkg/meshes/meshes.blood",
          "2 => { out.push(f32_at(b, base)); out.push(f32_at(b, base + 4)); out.push(f32_at(b, base + 8)) },",
          "2 => { out.push(f32_at(b, base)); out.push(f32_at(b, base + 4)); out.push(f32_at(b, base + 4)) },")


def unpack(ctx):
    out = ctx.work / "meshes" / "data"
    # Written last, so that an extraction cut short is done again.
    done = out / "complete"
    if not done.exists() or done.read_text() != str(ctx.data):
        shutil.rmtree(out, ignore_errors=True)
        extract_gaza.extract(str(ctx.data), str(out))
        done.write_text(str(ctx.data))
    return out


_oracle = None


def oracle(ctx):
    global _oracle
    if _oracle is None:
        _oracle = ctx.cxx_compile([check_meshes.HERE / "oracle.cpp", *check_meshes.TUS], check_meshes.CXXFLAGS,
                                  ctx.work / "meshes" / "oracle", link=check_meshes.LINK)
    return _oracle


def check(ctx, damaged):
    name = "meshes-damaged" if damaged else "meshes"
    data = unpack(ctx)
    engine = oracle(ctx)
    ws = ctx.workspace(name, mutations=[DAMAGE] if damaged else [])
    port = ctx.blood_build(ws, "meshes_check.main", ctx.work / "meshes" / name)
    results = {}
    try:
        for kind in check_meshes.KINDS:
            files = check_meshes.mesh_files(data, kind)
            if not files:
                raise common.Failed(f"no {kind} meshes came out of {ctx.data}")
            results[kind] = check_meshes.compare(kind, port, engine, files, ctx.work / "meshes", run=ctx.run)
    except check_meshes.CheckFailed as error:
        raise common.Failed(str(error))

    total = {key: sum(r[key] for r in results.values())
             for key in ("meshes", "vertex_floats", "indices", "rejected_by_both", "bad_indices", "bad_ranges")}
    mismatches = [m for r in results.values() for m in r["mismatches"]]
    note = (f"{results['static']['meshes']:,} static and {results['bundled']['meshes']:,} bundled gaza_2 meshes, "
            f"{total['vertex_floats']:,} vertex floats and {total['indices']:,} indices compared bit for bit; "
            "the C++ time has no vertex decoding, which its GPU does")
    for key, text in (("rejected_by_both", "files both readers reject"), ("bad_indices", "Blood indices past a draw"),
                      ("bad_ranges", "Blood draws past the index buffer")):
        if total[key]:
            note += f"; {total[key]:,} {text}"
    for field, seen in check_meshes.by_field(mismatches).items():
        e = seen["example"]
        path = e["path"].removeprefix(str(data) + "/")
        note += (f"; {field} differs in {seen['meshes']:,} meshes ({seen['places']:,} places), first {path} "
                 f"{e['where']}: Blood {e['blood']}, C++ {e['cpp']}")
    return [common.Row(NAME, "functions", total["meshes"], len(mismatches),
                       sum(r["cpp_ns"] for r in results.values()) / total["meshes"],
                       sum(r["blood_ns"] for r in results.values()) / total["meshes"], note)]
