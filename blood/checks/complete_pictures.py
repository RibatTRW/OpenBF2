"""The Pictures row: 20 places and 20 moments of play, each with two C++ pictures and one Blood picture.

The allowed difference is measured, never set: on each view a pixel may differ from a C++ picture by
as much as the two C++ pictures of that same view differ at the 99.9th percentile (parity.py's rule).
A view is keyed by kind (place or moment) and name in views.tsv beside the pictures:
    kind<TAB>name
and its files are cpp-<name>-1.png, cpp-<name>-2.png and blood-<name>.png.
"""
import pathlib

from live import png

PLACES = 20
MOMENTS = 20
MANIFEST = "views.tsv"


def distances(a, b):
    if len(a) != len(b):
        raise ValueError("two pictures of different sizes")
    return bytearray(max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2]))
                     for i in range(0, len(a), 3))


def allowed_difference(one, two):
    """The pixel difference two C++ pictures of one view reach at the 99.9th percentile."""
    ordered = sorted(distances(one, two))
    if not ordered:
        return 0
    return ordered[min(len(ordered) - 1, int(len(ordered) * 0.999))]


def view_differences(one, two, blood):
    """How many pixels of a Blood picture exceed the allowance measured from two C++ pictures."""
    if not (len(one) == len(two) == len(blood)):
        raise ValueError("the pictures of one view differ in size")
    allowed = allowed_difference(one, two)
    to_one, to_two = distances(blood, one), distances(blood, two)
    return sum(min(a, b) > allowed for a, b in zip(to_one, to_two)), allowed


def evaluate(pictures_dir):
    folder = pathlib.Path(pictures_dir)
    if not (folder / MANIFEST).is_file():
        return {"result": "not checked", "cases": 0, "differences": None,
                "note": f"needs views.tsv listing 20 places and 20 moments and two C++ pictures and one Blood picture "
                        f"for each; none found under {folder}"}
    views, problems = [], 0
    for line in (folder / MANIFEST).read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        words = line.split("\t")
        if len(words) != 2 or words[0] not in ("place", "moment"):
            problems += 1
            continue
        views.append((words[0], words[1]))
    places = sum(kind == "place" for kind, _ in views)
    moments = sum(kind == "moment" for kind, _ in views)
    if places != PLACES or moments != MOMENTS:
        problems += 1
    reference_missing = [name for _, name in views
                         if not (folder / f"cpp-{name}-1.png").is_file() or not (folder / f"cpp-{name}-2.png").is_file()]
    blood_missing = [name for _, name in views if not (folder / f"blood-{name}.png").is_file()]
    if reference_missing:
        return {"result": "not checked", "cases": len(views), "differences": None,
                "note": f"{len(views)} views named; {len(reference_missing)} have no pair of C++ pictures"}
    if blood_missing:
        return {"result": "not built", "cases": len(views), "differences": None,
                "note": f"C++ pictures are present; {len(blood_missing)} views have no Blood picture "
                        f"(the Blood capture at these views is not built)"}
    differences = problems
    for _, name in views:
        _, _, one = png.read(folder / f"cpp-{name}-1.png")
        _, _, two = png.read(folder / f"cpp-{name}-2.png")
        _, _, blood = png.read(folder / f"blood-{name}.png")
        differing, _ = view_differences(one, two, blood)
        differences += differing
    note = (f"{places} places and {moments} moments; allowance measured from each view's two C++ pictures; "
            f"{differences} differing pixels")
    return {"result": "same" if differences == 0 else "different", "cases": len(views),
            "differences": differences, "note": note}
