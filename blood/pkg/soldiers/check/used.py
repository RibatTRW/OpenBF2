"""Finds the soldiers, kits, weapons, skeletons and scripts gaza_2's two teams can use."""
import re

TEAMS = ("hamas", "idf")
# Every soldier gets these from the body armour scripts in soldiers/common, not from his own.
SHARED = [("moves" if n.endswith(".inc") else "skeleton", "objects/soldiers/common/animations/" + n)
          for n in ("animationsystem1p.inc", "animationsystem3p.inc", "1p_setup.ske", "3p_setup.ske")]


def templates(data):
    """Object templates and geometry templates by lower-case name, from every script under objects/."""
    objects, shapes = {}, {}
    for path in sorted((data / "objects").rglob("*")):
        if path.suffix not in (".con", ".tweak", ".inc"):
            continue
        folder = str(path.parent.relative_to(data))
        now = None
        for line in path.read_text(errors="replace").splitlines():
            w = line.split()
            if len(w) < 2:
                continue
            k = w[0].lower()
            if k == "objecttemplate.create" and len(w) > 2:
                now = objects.setdefault(w[2].lower(), {"kids": []})
                now["type"] = w[1].lower()
            elif k in ("objecttemplate.active", "objecttemplate.activesafe"):
                now = objects.setdefault(w[-1].lower(), {"kids": [], "type": ""})
            elif k == "geometrytemplate.create" and len(w) > 2:
                shapes[w[2].lower()] = (w[1].lower(), folder)
            elif now is None:
                continue
            elif k == "objecttemplate.addtemplate":
                now["kids"].append(w[1].lower())
            elif k.startswith("objecttemplate."):
                now[k[15:]] = w[1].lower()
    return objects, shapes


def gaza_2(data):
    """(kind, path) of each file, as the Blood program's `open` command takes them."""
    objects, shapes = templates(data)
    found = {}

    def add(kind, path):
        path = path and path.replace("\\", "/")
        if path and (data / path).exists():
            found[(kind, path)] = True

    def mesh(kind, name):
        if name in shapes:
            what, folder = shapes[name]
            add(kind, f"{folder}/meshes/{name}.{what}".lower())

    for kind, path in SHARED:
        add(kind, path)
    for name in sorted(objects):
        t = objects[name]
        if t["type"] == "soldier" and re.match(r"pr_(idf|hamas)_soldier", name):
            mesh("skinned", t.get("geometry"))
    weapons = set()
    for team in TEAMS:
        for path in sorted((data / "objects/kits" / team).rglob("*")):
            if path.suffix not in (".con", ".tweak", ".inc"):
                continue
            for m in re.finditer(r"(?im)^\s*ObjectTemplate\.create\s+Kit\s+(\S+)", path.read_text(errors="replace")):
                kit = objects[m[1].lower()]
                mesh("skinned", kit.get("geometry"))
                weapons.update(kit["kids"])
    for name in sorted(weapons):
        t = objects.get(name, {})
        mesh("weapon", t.get("geometry"))
        for person in ("1p", "3p"):
            add("moves", t.get("animationsystem" + person))
    return list(found)
