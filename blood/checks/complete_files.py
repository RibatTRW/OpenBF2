"""The Files row: every file of the C++ client build in a client system is followed in Blood or excepted.

complete-files.tsv beside this file is the client file list (1,824 files, 378,917 lines without blanks
and comments): the exported client list plus client files its sizing rules left out. complete-coverage.tsv
says which files Blood follows and which the exception list names. A followed file is covered only while
its Blood file exists and its anchor declaration occurs once at the start of a code line as a whole name;
breaking or sharing that matched line makes the row report the file as no longer covered.
"""
import pathlib
import re

MANIFEST = "complete-files.tsv"
COVERAGE = "complete-coverage.tsv"

EXCEPTIONS = {
    "voice-chat": "voice chat",
    "internet-server-list": "internet server list and accounts (service gone)",
    "punkbuster": "PunkBuster",
    "rumble": "rumble",
    "editor-lightmap-tools": "the editor, light map making and debug tools",
    "hosting-in-client-process": "hosting inside the client's own process (Blood starts the C++ server beside itself)",
    "direct3d-metal": "Direct3D and Metal (Blood draws with OpenGL)",
}

# Each category names only the paths it may cover; an arbitrary file cannot claim it.
EXCEPTION_PATHS = {
    "voice-chat": re.compile(r"^(Game/(Voip|Voice)|VoipServer|.*(Voip|Haptic|Rumble)).*"),
    "internet-server-list": re.compile(r"^(Menu/Internet|Game/(MatchMaking|AutoPatch|Persistence|ProfileManager)).*"),
    "punkbuster": re.compile(r"^(.*/)?PunkBuster[A-Za-z0-9_]*\.(h|cpp|inl)$"),
    "rumble": re.compile(r".*(Rumble|Haptic).*"),
    "editor-lightmap-tools": re.compile(
        r"^(.*/)?(.*Editor.*|.*Lightmap.*|.*LightMap.*|.*Debug.*|.*StatsMonitor.*|.*ToolObject.*|"
        r".*PerformanceLogging.*|GeomMisc/DrawPrimitives.*)$"),
    "hosting-in-client-process": re.compile(r"^Game/GameServerSettings\.(cpp|h)$"),
    "direct3d-metal": re.compile(r"^(RendDX9|RendMisc|.*Direct3D.*|.*Metal.*)$"),
}

DECLARATION = re.compile(r"^(?:pub\s+|priv\s+)?(?:fn|struct|enum|const|let)\s+")

# One real Blood code line the Files row covers, changed in a scratch copy by the Broken copy row.
DAMAGE = ("pkg/walk/mesh.blood", "pub fn read_mesh(data: [u8]) -> Mesh fails { BadMesh } {",
          "pub fn read_mesh_broken(data: [u8]) -> Mesh fails { BadMesh } {")


def _lines(path):
    out = []
    for line in pathlib.Path(path).read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            out.append(line.split("\t"))
    return out


def anchor_lines(text, anchor):
    """Code declarations at line start outside comments that match `anchor` as a whole name."""
    if not DECLARATION.match(anchor):
        return []
    found = []
    in_block = False
    for raw in text.splitlines():
        line = raw.strip()
        if in_block:
            if "*/" in line:
                in_block = False
            continue
        if line.startswith("/*"):
            if "*/" not in line:
                in_block = True
            continue
        if not line or line.startswith("//") or line.startswith("#"):
            continue
        if not raw.startswith(anchor) or not DECLARATION.match(raw):
            continue
        if anchor[-1].isalnum() or anchor[-1] == "_":
            following = raw[len(anchor):len(anchor) + 1]
            if following and (following.isalnum() or following == "_"):
                continue
        found.append(raw)
    return found


def anchor_count(text, anchor):
    """Count code declarations at line start outside comments that match `anchor` as a whole name."""
    return len(anchor_lines(text, anchor))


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
            files[path] = [system, number, followed]
            order.append(path)
    total = sum(value[1] for value in files.values())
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
    anchor_uses = {}
    matched_anchors = {}
    for path, (kind, target, anchor) in claims.items():
        if kind != "followed" or path not in manifest:
            continue
        file = (blood_root / target).resolve()
        if blood_root.resolve() not in file.parents or not file.is_file():
            continue
        lines = anchor_lines(file.read_text(encoding="utf-8"), anchor)
        if len(lines) == 1:
            key = (target, lines[0])
            matched_anchors[path] = key
            anchor_uses.setdefault(key, []).append(path)
    for path, (system, lines, was_followed) in manifest.items():
        claim = claims.get(path)
        if claim is None:
            unnamed += 1
            continue
        kind, target, anchor = claim
        if kind == "exception":
            allowed = EXCEPTION_PATHS.get(target)
            if target in EXCEPTIONS and allowed is not None and allowed.match(path):
                exceptions += 1
            else:
                invalid += 1
                bad_claims.append(f"{path}: exception {target} does not cover this path")
        elif kind == "followed":
            file = (blood_root / target).resolve()
            within = blood_root.resolve() in file.parents
            if not within or not file.is_file():
                broken += 1
                bad_claims.append(f"{path}: no Blood file {target}")
            elif path not in matched_anchors:
                broken += 1
                bad_claims.append(f"{path}: anchor declaration not found once in {target}")
            elif len(anchor_uses[matched_anchors[path]]) > 1:
                invalid += 1
                others = ", ".join(p for p in anchor_uses[matched_anchors[path]] if p != path)
                bad_claims.append(f"{path}: anchor line in {target} is shared with {others}")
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
        differences += len(missing) + len(mismatched)
        list_note = (f"; against the client list in {pathlib.Path(client_list).name}: "
                     f"{len(missing)} missing, {len(mismatched)} with another system, count or followed flag, "
                     f"{len(extra)} extra client files added by this check")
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
