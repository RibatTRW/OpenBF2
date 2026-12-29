"""The Pictures row: 20 places and 20 moments of play, each with two C++ pictures and one Blood picture.

The allowed difference is measured, never set: on each view a pixel may differ from a C++ picture by
as much as the two C++ pictures of that same view differ at the 99.9th percentile (parity.py's rule).
A view is keyed by kind (place or moment) and name in views.tsv beside the pictures:
    kind<TAB>name
and its files are cpp-<name>-1.png, cpp-<name>-2.png and blood-<name>.png. A C++ picture of one
colour, a picture repeated across views and a Blood picture older than the Blood sources are refused,
so two blank sides cannot agree and an old capture cannot pass.
"""
import hashlib
import pathlib
import struct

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


def single_colour(pixels):
    """True when every RGB pixel of a picture is the same colour (or it has none)."""
    if not pixels:
        return True
    first = pixels[:3]
    return all(pixels[i:i + 3] == first for i in range(3, len(pixels), 3))


def picture_key(width, height, pixels):
    return hashlib.sha256(struct.pack("<II", width, height) + pixels).digest()


def view_differences(one, two, blood):
    """How many pixels of a Blood picture exceed the allowance measured from two C++ pictures."""
    if not one or not (len(one) == len(two) == len(blood)):
        raise ValueError("the pictures of one view are empty or differ in size")
    pair = distances(one, two)
    if max(pair) >= 255:
        raise ValueError("the two C++ pictures span the full range and give no usable allowance")
    allowed = allowed_difference(one, two)
    if allowed >= 255:
        raise ValueError("the two C++ pictures give the full-range allowance")
    to_one, to_two = distances(blood, one), distances(blood, two)
    return sum(min(a, b) > allowed for a, b in zip(to_one, to_two)), allowed


def evaluate(pictures_dir, source_mtime=0):
    folder = pathlib.Path(pictures_dir)
    if not (folder / MANIFEST).is_file():
        return {"result": "not checked", "cases": 0, "differences": None,
                "note": f"needs views.tsv listing 20 places and 20 moments and two C++ pictures and one Blood picture "
                        f"for each; none found under {folder}"}
    views, problems = [], 0
    seen_views, seen_names = set(), set()
    for line in (folder / MANIFEST).read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        words = line.split("\t")
        if len(words) != 2 or words[0] not in ("place", "moment") or not words[1]:
            problems += 1
            continue
        view = (words[0], words[1])
        if view in seen_views or words[1] in seen_names:
            problems += 1
        seen_views.add(view)
        seen_names.add(words[1])
        views.append(view)
    places = sum(kind == "place" for kind, _ in views)
    moments = sum(kind == "moment" for kind, _ in views)
    if places != PLACES or moments != MOMENTS or len(views) != PLACES + MOMENTS:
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
    stale = 0
    seen_pictures = [set(), set(), set()]
    for _, name in views:
        w1, h1, one = png.read(folder / f"cpp-{name}-1.png")
        w2, h2, two = png.read(folder / f"cpp-{name}-2.png")
        blood_path = folder / f"blood-{name}.png"
        wb, hb, blood = png.read(blood_path)
        if source_mtime and blood_path.stat().st_mtime < source_mtime:
            stale += 1
            differences += 1
        if w1 <= 0 or h1 <= 0 or (w1, h1) != (w2, h2) or (w1, h1) != (wb, hb):
            differences += 1
            continue
        repeated = False
        for index, picture in enumerate(((w1, h1, one), (w2, h2, two), (wb, hb, blood))):
            key = picture_key(*picture)
            if key in seen_pictures[index]:
                repeated = True
            else:
                seen_pictures[index].add(key)
        if repeated:
            differences += 1
            continue
        if single_colour(one) or single_colour(two):
            differences += 1
            continue
        try:
            differing, _ = view_differences(one, two, blood)
        except ValueError:
            differences += 1
            continue
        differences += differing
    note = (f"{places} places and {moments} moments; allowance measured from each view's two C++ pictures; "
            f"{differences} differing pixels")
    if stale:
        note += f"; {stale} Blood pictures are older than the Blood sources"
    return {"result": "same" if differences == 0 else "different", "cases": len(views),
            "differences": differences, "note": note}
