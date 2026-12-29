"""The F4 menu natives against the C++ functions in SwiffPlayer.cpp and SwiffNativesRecovered.inl.

Both sides receive the same 100 random argument rows for each offered function and print the host
calls and the answer; every call and answer must match.
"""
import difflib
import time

import common

NAME = "f4"
# A damaged copy: one changed formula in the sprint answer, which the comparison must catch.
DAMAGE = ("pkg/flash/natives/match/menus.blood",
          "result = .Number(1.0 - factor)",
          "result = .Number(1.0 + factor)")

CODE = common.REPO / "Code" / "BF2"
EXT = CODE / "External"
CHECKS = common.CHECKS
GAMESWF = ["gameswf_action.cpp", "gameswf_button.cpp", "gameswf_dlist.cpp", "gameswf_font.cpp",
           "gameswf_fontlib.cpp", "gameswf_impl.cpp", "gameswf_log.cpp", "gameswf_morph2.cpp",
           "gameswf_render.cpp", "gameswf_shape.cpp", "gameswf_sound.cpp", "gameswf_stream.cpp",
           "gameswf_string.cpp", "gameswf_styles.cpp", "gameswf_tesselate.cpp", "gameswf_text.cpp",
           "gameswf_timers.cpp", "gameswf_types.cpp", "gameswf_xml.cpp"]
BASE = ["config.cpp", "container.cpp", "file_util.cpp", "image.cpp", "image_filters.cpp", "membuf.cpp",
        "tu_file.cpp", "tu_random.cpp", "tu_timer.cpp", "tu_types.cpp", "utf8.cpp", "utility.cpp"]
FLAGS = ["-pipe", "-std=gnu++14", "-O0", "-w", "-fno-strict-aliasing", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-fms-extensions", "-fpermissive", "-ffunction-sections",
         "-fdata-sections", "-pthread", "-DNDEBUG", f"-include{CODE}/Core/PlatformCompat.h",
         f"-include{CODE}/Core/BuildConfig.h", "-DDEDICATED=0", "-DBF2_PLATFORM_POSIX", "-D_LINUX",
         "-D_ITERATOR_DEBUG_LEVEL=0", "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1",
         "-DBF2_NATIVE_X87=1", "-DBF2_IMAGE_SWIFFPLAYER=1"]


def build_cpp(ctx):
    sources = [CHECKS / "cpp" / "f4.cpp", CHECKS / "cpp" / "f4_support.cpp",
               EXT / "gameswf" / "SwiffPlayer" / "SwiffPlayer.cpp",
               *[EXT / "gameswf" / n for n in GAMESWF], *[EXT / "base" / n for n in BASE]]
    return ctx.cxx_compile(sources, FLAGS, ctx.work / "f4-oracle",
                           includes=[common.REPO / "Code", CODE, EXT, EXT / "gameswf", CHECKS / "cpp"],
                           link=["-Wl,--gc-sections", "-pthread", "-lz"])


def check(ctx, damaged):
    oracle = build_cpp(ctx)
    name = "f4-damaged" if damaged else "f4"
    ws = ctx.workspace(name, mutations=[DAMAGE] if damaged else [], programs=["check_f4"])
    blood = ctx.blood_build(ws, "check_f4.main", ctx.work / f"{name}-blood")
    out_file = ctx.work / f"{name}-blood.out"
    cpp = ctx.run([oracle])
    ctx.run([blood, out_file])
    cpp_lines = cpp.stdout.splitlines()
    blood_lines = out_file.read_text(errors="replace").splitlines()
    cases = sum(1 for line in cpp_lines if line.startswith("CASE "))
    differences = sum(1 for a, b in zip(cpp_lines, blood_lines) if a != b)
    differences += abs(len(cpp_lines) - len(blood_lines))
    note = f"{cases} cases, {len(cpp_lines)} lines compared exactly (call trace and answer)"
    if differences:
        diff = list(difflib.unified_diff(cpp_lines, blood_lines, "C++", "Blood", n=2))
        preview = " | ".join(diff[2:14])
        note += f"; first difference: {preview}"
    return [common.Row(NAME, "menu calls", cases, differences, 0, 0, note)]
