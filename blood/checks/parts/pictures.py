"""Pictures from a fixed place: the Blood viewer at the C++ client's spawn screen camera.

The allowed difference is measured, never set: a pixel may differ from a C++ picture by as much as all but
one in a thousand pixels differed between two C++ pictures of the same place.
"""
import time
import zipfile

import common
from live import png

NAME = "pictures"
DAMAGE = ("pkg/scene/shaders.blood", "color = vec4(fogged(rgb, at), 1.0);", "color = vec4(fogged(rgb, at) * 0.8, 1.0);")


def spawn_place(data):
    """The level's camera before the first spawn, from the player's own copy, as the viewer's `--shots` takes it."""
    with zipfile.ZipFile(data / "mods/pr/levels/gaza_2/server.zip") as z:
        name = next(n for n in z.namelist() if n.lower() == "init.con")
        for line in z.read(name).decode("latin-1").splitlines():
            words = line.split()
            if len(words) == 3 and words[0].lower() == "gamelogic.setbeforespawncamera":
                position, turn = (word.split("/") for word in words[1:])
                # The viewer takes no roll.
                return "spawn " + " ".join(str(float(value)) for value in position + turn[:2])
    raise common.Failed("gaza_2's init.con sets no camera before the first spawn")


def distances(a, b):
    return bytearray(max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2]))
                     for i in range(0, len(a), 3))


def check(ctx, damaged):
    first, second = (ctx.recordings / f"cpp-spawn-{n}.png" for n in (1, 2))
    if not (first.exists() and second.exists()):
        return [common.Row(NAME, "spawn screen", note="needs two C++ pictures; run with --live")]
    if not ctx.live:
        return [common.Row(NAME, "spawn screen", note="the Blood viewer loads the whole map; run with --live")]
    width, height, one = png.read(first)
    size_two = png.read(second)
    if size_two[:2] != (width, height):
        raise common.Failed("the two C++ pictures differ in size")
    two = size_two[2]
    between = sorted(distances(one, two))
    allowed = between[int(len(between) * 0.999)]

    ws = ctx.workspace("pictures-damaged" if damaged else "pictures", mutations=[DAMAGE] if damaged else [])
    program = ws / "view"
    ctx.blood_build(ws, "view.main", program)
    out = ctx.work / ("pictures-damaged" if damaged else "pictures-out")
    out.mkdir(parents=True, exist_ok=True)
    (out / "place.txt").write_text(spawn_place(ctx.data) + "\n")
    started = time.monotonic()
    # Offscreen: a scaled desktop would enlarge a window, and the pictures have to be the same size.
    ctx.run([program, "--game", ctx.data, "--width", width, "--height", height, "--no-text",
             "--shots", out / "place.txt", out], env=dict(ctx.data_env(), SDL_VIDEO_DRIVER="offscreen"), timeout=300)
    seconds = time.monotonic() - started
    if not (out / "spawn.png").exists():
        raise common.Failed("the Blood viewer saved no picture")
    blood_width, blood_height, blood = png.read(out / "spawn.png")
    if (blood_width, blood_height) != (width, height):
        raise common.Failed(f"the Blood picture is {blood_width}x{blood_height}, the C++ one {width}x{height}")
    to_one, to_two = distances(blood, one), distances(blood, two)
    differs = [min(a, b) > allowed for a, b in zip(to_one, to_two)]
    seen = ctx.work / "pictures-clean.mask"
    if damaged:
        clean = seen.read_bytes()
        differences = sum(d and not c for d, c in zip(differs, clean))
    else:
        seen.write_bytes(bytes(differs))
        differences = sum(differs)
    mean = sum(abs(a - b) for a, b in zip(blood, one)) / len(blood)
    mean_runs = sum(abs(a - b) for a, b in zip(one, two)) / len(one)
    note = (f"{width}x{height}; two C++ runs: mean difference {mean_runs:.2f} of 255, allowed per pixel {allowed}; "
            f"Blood against C++: mean {mean:.2f}; one start of the Blood viewer to the saved picture took {seconds:.1f} s")
    return [common.Row(NAME, "spawn screen", width * height, differences, note=note)]
