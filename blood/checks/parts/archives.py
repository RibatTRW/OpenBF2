"""pkg/archives against the engine's FileManager.cpp and ZipArchive.cpp.

Both sides mount mods/pr and one level (BF2_BLOOD_LEVEL, or Gaza), then answer for every path either of them offers: which zip entry
(or disk file) they take, its size and CRC, and for a fixed sample the bytes themselves.
"""
import common

NAME = "archives"
# Reading every byte on both sides takes about three minutes, and parity runs each part twice. Another
# entry winning already shows in archive, size and CRC, so whole bytes are read for a sample.
EVERY = 40
LOOSE_LIMIT = 16 << 20
# The clean run's differences, which the damaged run must not count as its damage being caught.
undamaged = set()

CODE = common.REPO / "Code" / "BF2"
EXT = CODE / "External"
ENGINE = ["IO/File/FileManager.cpp", "IO/File/ZipArchive.cpp", "IO/File/ZipArchiveHandler.cpp",
          "IO/File/UnixFileSystem.cpp", "IO/File/UnixFileStream.cpp", "IO/Stream/MemStream.cpp",
          "Core/StringUtil.cpp", "Core/ClassManager.cpp", "Core/Debug.cpp",
          "Platform/macOS/ClientPaths.cpp"]
ZLIB = ["adler32", "crc32", "inffast", "inflate", "inftrees", "zutil", "contrib/minizip/ioapi",
        "contrib/minizip/unzip"]
INCLUDES = [CODE, EXT / "zlib-1.2.3", EXT / "zlib-1.2.3" / "contrib" / "minizip"]
# The Linux client's build (blood/pkg/walk/check/engine.mk).
FLAGS = ["-std=gnu++14", "-O1", "-w", "-fno-strict-aliasing", "-fwrapv", "-fno-delete-null-pointer-checks",
         "-fms-extensions", "-fpermissive", "-ffunction-sections", "-fdata-sections", "-pthread",
         f"-include{CODE}/Core/PlatformCompat.h", f"-include{CODE}/Core/BuildConfig.h",
         "-DDEDICATED=0", "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-D_ITERATOR_DEBUG_LEVEL=0",
         "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1", "-DBF2_NATIVE_X87=1"]


def build_oracle(ctx):
    out = ctx.work / "archives-oracle"
    zdir = ctx.work / "archives-zlib.o"
    zdir.mkdir(parents=True, exist_ok=True)
    zlib = []
    for name in ZLIB:
        obj = zdir / (name.rsplit("/", 1)[-1] + ".o")
        ctx.run(["nice", "-n", "15", "gcc", "-O1", "-w", "-ffunction-sections", f"-I{EXT}/zlib-1.2.3",
                 "-c", EXT / "zlib-1.2.3" / f"{name}.c", "-o", obj])
        zlib.append(obj)
    wraps = [f"-Wl,--wrap={f}" for f in ("unzOpen", "unzOpenCurrentFile", "open")]
    return ctx.cxx_compile([common.CHECKS / "cpp" / "archives.cpp", *[CODE / s for s in ENGINE]], FLAGS, out,
                           includes=INCLUDES, link=[*zlib, "-Wl,--gc-sections", "-pthread", *wraps, "-lcrypto"])


def build_blood(ctx, damaged):
    mutations = []
    if damaged:
        # The newest mount at a key wins instead of the oldest.
        mutations = [("pkg/archives/archives.blood",
                      "for i in 0..a.mounts.len() {\n        if a.mounts[i].key == best_key",
                      "for n in 0..a.mounts.len() {\n        let i = a.mounts.len() - 1 - n\n"
                      "        if a.mounts[i].key == best_key")]
    name = "archives-damaged" if damaged else "archives"
    ws = ctx.workspace(name, mutations=mutations, programs=["check_archives"])
    return ctx.blood_build(ws, "check_archives.main", ctx.work / f"{name}-blood")


def lines(path):
    return path.read_bytes().decode("utf-8", "surrogateescape").split("\n")[:-1]


def timing(result):
    return dict(f.split("=") for f in result.stdout.split())


def check(ctx, damaged):
    if not (ctx.data / "mods" / "pr").is_dir():
        raise common.Failed(f"no mods/pr under {ctx.data}")
    oracle = build_oracle(ctx)
    blood = build_blood(ctx, damaged)
    tag = "-damaged" if damaged else ""
    out = lambda name: ctx.work / f"archives-{name}{tag}.tsv"
    root = ctx.data / "mods" / "pr"
    nice = ["nice", "-n", "15"]

    listed = ctx.run([*nice, oracle, "list", ctx.data, out("cpp-list")])
    ctx.run([*nice, blood, "list", root, out("blood-list")])
    holders = dict((p, int(n)) for p, n in (line.rsplit("\t", 1) for line in lines(out("cpp-list"))))
    blood_paths = set(lines(out("blood-list")))
    paths = sorted(set(holders) | blood_paths)
    if not paths:
        raise common.Failed("neither side lists a path")

    def small_loose(p):
        for mod in ("pr", "bf2"):
            file = ctx.data / "mods" / mod / p
            if file.is_file():
                return file.stat().st_size <= LOOSE_LIMIT
        return False

    full = {p for i, p in enumerate(paths) if i % EVERY == 0 or holders.get(p, 0) > 1 or small_loose(p)}
    out("list").write_bytes("".join(f"{int(p in full)}\t{p}\n" for p in paths).encode("utf-8", "surrogateescape"))

    cpp_run = ctx.run([*nice, oracle, "read", ctx.data, out("list"), out("cpp")])
    blood_run = ctx.run([*nice, blood, "read", root, out("list"), out("blood")])

    def answers(file):
        found = {}
        for line in lines(file):
            path, source, size, crc, digest = line.split("\t")
            # Blood names files from the data folder, the engine relative to it, each with its own
            # letter case.
            source = source.replace(f"{ctx.data}/", "").lower()
            found[path] = (source, size, crc, digest)
        return found

    cpp, ours = answers(out("cpp")), answers(out("blood"))
    different = [p for p in paths if cpp.get(p) != ours.get(p)]
    if damaged:
        different = [p for p in different if p not in undamaged]
    else:
        undamaged.clear()
        undamaged.update(different)
    out("differences").write_bytes("".join(
        f"{p}\tC++ {cpp.get(p)}\tBlood {ours.get(p)}\n" for p in different).encode("utf-8", "surrogateescape"))

    cpp_time, blood_time = timing(cpp_run), timing(blood_run)
    both_missing = sum(1 for p in paths if cpp.get(p, ("",))[0] == "missing" and ours.get(p, ("",))[0] == "missing")
    mounts = next((w for w in listed.stderr.split() if w.startswith("mounts=")), "mounts=?")
    note = (f"engine {mounts}; winner, size and CRC compared for every path (disk files by name and size), "
            f"bytes (SHA-256) for {len(full):,}: every path with more than one holder, loose files up to "
            f"{LOOSE_LIMIT >> 20} MiB and every {EVERY}th path; times are per full read; "
            f"FileManager::readFile and open disagree on {cpp_time['readfile_differs']} of those")
    if damaged:
        note += "; counts only paths the damage newly made differ"
    if both_missing:
        note += f"; {both_missing:,} paths neither side can open"
    if different:
        base = sum(1 for p in different if cpp.get(p, ("",))[0].startswith("loose:mods/bf2/"))
        if base:
            note += f"; {base:,} of the differences are files the engine takes from mods/bf2, which Blood does not search"
        p = different[0]
        note += f"; first of {len(different):,} in {out('differences')}: {p}: C++ {cpp.get(p)}, Blood {ours.get(p)}"
    return [common.Row(NAME, "functions", cases=len(paths), differences=len(different),
                       cpp_ns=int(cpp_time["ns"]) / max(1, int(cpp_time["timed"])),
                       blood_ns=int(blood_time["ns"]) / max(1, int(blood_time["timed"])), note=note)]
