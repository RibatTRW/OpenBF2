"""The Files row: every file of the C++ client build in a client system is followed in Blood or excepted.

The client file list is complete-files.tsv beside this file, copied from client_sizes.py's client
systems (1,763 files, 362,373 lines without blanks and comments). complete-coverage.tsv says which of
those files Blood follows and which the client plan's exception list names. A followed
file is only covered while its Blood file exists and its anchor line occurs exactly once there, so
breaking that line makes the row report the file as no longer covered.
"""
import pathlib

MANIFEST = "complete-files.tsv"
COVERAGE = "complete-coverage.tsv"
EXPECTED_FILES = 1763
EXPECTED_LINES = 362373

EXCEPTIONS = {
    "voice-chat": "voice chat",
    "internet-server-list": "internet server list and accounts (service gone)",
    "punkbuster": "PunkBuster",
    "rumble": "rumble",
    "editor-lightmap-tools": "the editor, light map making and debug tools",
    "hosting-in-client-process": "hosting inside the client's own process (Blood starts the C++ server beside itself)",
    "direct3d-metal": "Direct3D and Metal (Blood draws with OpenGL)",
}

# One real Blood code line the Files row covers, changed in a scratch copy by the Broken copy row.
DAMAGE = ("pkg/walk/mesh.blood", "pub fn read_mesh(data: [u8]) -> Mesh fails { BadMesh } {",
          "pub fn read_mesh_broken(data: [u8]) -> Mesh fails { BadMesh } {")


def _lines(path):
    out = []
    for line in pathlib.Path(path).read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            out.append(line.split("\t"))
    return out


def read_manifest(checks_dir):
    files = {}
    order = []
    problems = 0
    for words in _lines(pathlib.Path(checks_dir) / MANIFEST):
        if len(words) != 4:
            problems += 1
            continue
        system, lines, path, followed = words
        try:
            number = int(lines.replace(",", ""))
        except ValueError:
            problems += 1
            continue
        if path in files:
            problems += 1
            files[path][2] = followed
        else:
            files[path] = (system, number, followed)
            order.append(path)
    total = sum(value[1] for value in files.values())
    if len(files) != EXPECTED_FILES or total != EXPECTED_LINES:
        problems += 1
    return files, total, problems


def read_coverage(checks_dir):
    claims = {}
    problems = 0
    for words in _lines(pathlib.Path(checks_dir) / COVERAGE):
        if len(words) != 4:
            problems += 1
            continue
        path, kind, target, anchor = words
        if path in claims:
            problems += 1
        claims[path] = (kind, target, anchor)
    return claims, problems


def read_client_list(path):
    listed = {}
    for words in _lines(path):
        if len(words) != 4:
            continue
        system, lines, name, followed = words
        try:
            listed[name] = (int(lines.replace(",", "")), followed)
        except ValueError:
            continue
    return listed


def evaluate(checks_dir, blood_root, client_list=None):
    """Returns counts, differences and a note for the Files row."""
    manifest, total, manifest_problems = read_manifest(checks_dir)
    claims, coverage_problems = read_coverage(checks_dir)
    blood_root = pathlib.Path(blood_root)
    differences = manifest_problems + coverage_problems
    followed = exceptions = unnamed = broken = invalid = stale = 0
    bad_claims = []
    for path, (system, lines, was_followed) in manifest.items():
        claim = claims.get(path)
        if claim is None:
            unnamed += 1
            continue
        kind, target, anchor = claim
        if kind == "exception":
            if target in EXCEPTIONS:
                exceptions += 1
            else:
                invalid += 1
                bad_claims.append(f"{path}: unknown exception {target}")
        elif kind == "followed":
            file = (blood_root / target).resolve()
            within = blood_root.resolve() in file.parents
            if not within or not file.is_file():
                broken += 1
                bad_claims.append(f"{path}: no Blood file {target}")
            elif file.read_text(encoding="utf-8").count(anchor) != 1:
                broken += 1
                bad_claims.append(f"{path}: anchor not found once in {target}")
            else:
                followed += 1
        else:
            invalid += 1
            bad_claims.append(f"{path}: unknown kind {kind}")
    for path in claims:
        if path not in manifest:
            stale += 1
            bad_claims.append(f"{path}: not a client file")
    differences += unnamed + broken + invalid + stale
    list_note = ""
    if client_list is not None:
        listed = read_client_list(client_list)
        missing = sorted(set(listed) - set(manifest))
        extra = sorted(set(manifest) - set(listed))
        mismatched = [path for path in set(listed) & set(manifest)
                      if listed[path] != (manifest[path][1], manifest[path][2])]
        differences += len(missing) + len(extra) + len(mismatched)
        list_note = (f"; against the client list in {pathlib.Path(client_list).name}: "
                     f"{len(missing)} missing, {len(extra)} extra, {len(mismatched)} with another system, "
                     f"count or followed flag")
    note = (f"{len(manifest):,} client files ({total:,} lines): {followed:,} followed in Blood, "
            f"{exceptions:,} on the exception list, {unnamed:,} unnamed; "
            f"{broken:,} followed claims broken, {invalid:,} bad exception claims, {stale:,} stale claims"
            f"{list_note}")
    if bad_claims:
        shown = "; ".join(bad_claims[:3])
        more = f" and {len(bad_claims) - 3} more" if len(bad_claims) > 3 else ""
        note += f" ({shown}{more})"
    return {
        "cases": len(manifest),
        "differences": differences,
        "files": len(manifest),
        "lines": total,
        "followed": followed,
        "exceptions": exceptions,
        "unnamed": unnamed,
        "broken": broken,
        "invalid": invalid,
        "stale": stale,
        "manifest_problems": manifest_problems,
        "coverage_problems": coverage_problems,
        "note": note,
    }
