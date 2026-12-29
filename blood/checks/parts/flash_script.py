"""The menus' script machine (pkg/flash/script) against the C++ player's own script engine.

Both sides run the same bytecode on clips that answer by the same rule, and print every call a script
makes of the game and every value it leaves: variables, registers, objects, functions, timers.
  random   10,000 short scripts written by `Writer`, from a fixed seed
  movies   every script of the menu movies in the game folder, movie by movie, then a call of every
           function they left
A script the C++ crashes on or never ends is left out on both sides and counted; the note says how many.
"""
import concurrent.futures
import os
import pathlib
import random
import re
import shutil
import struct
import subprocess
import zipfile
import zlib

import common

NAME = "flash_script"
CASES = 10000
SEED = 86
JOBS = 2
DAMAGE = ("pkg/flash/script/execute.blood", "0x0B => answer_two(mut m, e, .Number(number_at(m, e, 1) - number_at(m, e, 0))),",
          "0x0B => answer_two(mut m, e, .Number(number_at(m, e, 0) - number_at(m, e, 1))),")
MOVIES = ["mods/pr/content/bf2menu_client.zip", "mods/pr/content/menu_client.zip"]

CODE = common.REPO / "Code" / "BF2"
EXT = CODE / "External"
# The Linux client's build of gameswf.
FLAGS = ["-std=gnu++14", "-O1", "-w", "-fno-strict-aliasing", "-fwrapv", "-fno-delete-null-pointer-checks",
         "-fms-extensions", "-fpermissive", "-ffunction-sections", "-fdata-sections", "-pthread",
         f"-include{CODE}/Core/PlatformCompat.h", f"-include{CODE}/Core/BuildConfig.h", "-DNDEBUG",
         "-DDEDICATED=0", "-DBF2_PLATFORM_POSIX", "-D_LINUX", "-D_ITERATOR_DEBUG_LEVEL=0",
         "-DBF2_LINUX_CLIENT=1", "-DBF2_STATIC_PLUGINS=1", "-DBF2_NATIVE_X87=1", "-DBF2_IMAGE_SWIFFPLAYER"]
LINK = ["-Wl,--gc-sections", "-Wl,--wrap=_ZN9tu_string6resizeEi", "-Wl,--wrap=_ZNK7gameswf11ref_counted8drop_refEv"]
ENGINE = ["gameswf/gameswf_stream.cpp", "gameswf/gameswf_types.cpp", "gameswf/gameswf_log.cpp", "gameswf/gameswf_impl.cpp",
          "base/tu_file.cpp", "base/container.cpp", "base/tu_random.cpp", "base/utf8.cpp", "base/tu_types.cpp",
          "base/config.cpp"]
# In the C++ an object's text holds its address. The scratch copy numbers objects by the order they
# first became text, as the C++ side of the check does.
ORDER = [
    ("machine.blood", "    held: u32,\n    made: u32,\n}",
     "    held: u32,\n    made: u32,\n    shown: std.cell.Cell<u32>,\n    shown_function: std.cell.Cell<u32>,\n}"),
    ("machine.blood", "held: 0, made,\n",
     "held: 0, made, shown: std.cell.Cell.new(0), shown_function: std.cell.Cell.new(0),\n"),
    ("machine.blood", "    objects: Vec<Object>,\n",
     "    objects: Vec<Object>,\n    shown: std.cell.Cell<u32>,\n    shown_functions: std.cell.Cell<u32>,\n"),
    ("machine.blood", "objects: [], functions: []",
     "objects: [], shown: std.cell.Cell.new(0), shown_functions: std.cell.Cell.new(0), functions: []"),
    ("convert.blood", "<object ${address(id.at)}>",
     "<object ${order_of(m.objects[id.at.to_u64()].shown, m.shown)}>"),
    ("convert.blood", "<as_function ${address(id.at)}>",
     "<as_function ${order_of(m.objects[m.functions[id.at.to_u64()].statics.at.to_u64()].shown_function, m.shown_functions)}>"),
    ("convert.blood", 'fn address(at: u32) -> str { "0x${at + 1}" }', 'fn address(at: u32) -> str { "0x0" }'),
]

NAMES = ["a", "b", "c", "d", "A", "obj", "list", "text", "k1", "count", "Cls", "Sub", "f", "g", "missing"]
PLACES = ["this", "_root", "_level0", "_global", "k1.k2", "k1", "/k1", "/k1/k2", "obj.a", "_root.a", "k1:a", "/k1:b", "_global.a",
          "_root.k1.c", "..", "../a", "k1..", "Object", "String", "Key", "Math", "obj.b.c", "", ".", "/", "a.", "Cls.prototype", "list.0",
          "list.length", "_parent", "nowhere.a", "k1.k2:_x"]
TEXTS = ["", "0", "1", "-1", "12", "3.5", "0x1F", "1e3", " 7", "7 ", "abc", "ABC", "aBc,d,e", "3abc", "true", "false", "undefined",
         "null", "NaN", "Infinity", "-.5", ".", "+4", "a", "b", "a,b,,c", "\u00e4\u00f6\u20ac", "\U0001f600x", "0.1", "1e400", "-0", "00012", "length",
         "z" * 40, "FSCommand:go", "FSCommand:", "\x01\x7f", "10", "9", "2,1", "hello world"]
NUMBERS = [0.0, -0.0, 1.0, -1.0, 2.0, 3.0, 0.5, -0.5, 1.5, 2.5, 0.1, 100.0, 255.0, 256.0, 65535.0, 65536.0, 1e6, 1e15, 1e16, 1e21, 1e300,
           1e-7, 1.0 / 3, 123456.789, 2147483647.0, 2147483648.0, -2147483648.0, -2147483649.0, 4294967295.0, 4294967296.0, 9.3e18,
           float("inf"), float("-inf"), float("nan"), 5e-324, 16777217.0, -123.456]
WIDE = ["\u00e4\u00f6\u20ac", "\U0001f600x", "a\u00e9b\u20acc", "\u4e2d\u6587"]
EDGES = NUMBERS + TEXTS + [True, False, (2, b""), (3, b"")]
# The C library's pow is one step off the nearest number here; exact.blood gives the nearest.
LIBRARY_ROUNDS = ("pow", 1e21, "10")
LIST_METHODS = ["push", "pop", "shift", "unshift", "join", "concat", "reverse", "slice", "splice", "sort", "toString"]
TEXT_METHODS = ["split", "charAt", "charCodeAt", "concat", "indexOf", "lastIndexOf", "slice", "toLowerCase", "toUpperCase", "substr",
                "substring", "toString", "fromCharCode"]
MATH = ["abs", "acos", "asin", "atan", "ceil", "cos", "exp", "floor", "log", "random", "round", "sin", "sqrt", "tan", "atan2", "max", "min",
        "pow"]
KEY = ["getCode", "getAscii", "isDown", "isToggled", "addListener", "removeListener"]
TWO = [0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x13, 0x21, 0x3F, 0x47, 0x47, 0x47, 0x48, 0x49, 0x49, 0x60, 0x61, 0x62, 0x63,
       0x64, 0x65, 0x66, 0x67, 0x68]
ONE = [0x12, 0x14, 0x18, 0x4A, 0x4B, 0x50, 0x51, 0x32, 0x33, 0x30]


def act(code, data=b""):
    return bytes([code]) + (struct.pack("<H", len(data)) + data if code & 0x80 else b"")


def item(v):
    """One pushed value: text, a number, or a (type, bytes) pair."""
    if isinstance(v, str):
        return b"\0" + v.encode() + b"\0"
    if isinstance(v, bool):
        return bytes([5, v])
    if isinstance(v, int):
        return b"\7" + struct.pack("<i", v)
    if isinstance(v, float):
        raw = struct.pack("<d", v)
        return b"\6" + raw[4:] + raw[:4]
    return bytes([v[0]]) + v[1]


def push(*values):
    return act(0x96, b"".join(item(v) for v in values))


class Writer:
    """Writes scripts the way the menus' compiler lays them out, from a small set of names, so that they meet."""

    def __init__(self, rng):
        self.r = rng
        self.words = []
        self.inside = 0      # how deep in functions

    def text(self, v):
        if self.words and self.r.random() < 0.3:
            if v in self.words:
                n = self.words.index(v)
                return push((8, bytes([n]))) if self.r.random() < 0.7 else push((9, struct.pack("<H", n)))
        return push(v)

    def name(self):
        return self.r.choice(NAMES)

    def literal(self):
        r = self.r
        k = r.randrange(12)
        if k < 4:
            return self.text(r.choice(TEXTS))
        if k < 6:
            return push(r.randrange(-5, 12))
        if k < 8:
            return push(r.choice(NUMBERS))
        if k == 8:
            return push(r.random() < 0.5)
        if k == 9:
            return push((1, struct.pack("<f", r.choice([0.1, 1.0, -2.5, 1e10, 3.3]))))
        if k == 10:
            return push((r.choice([2, 3]), b""))
        return push((4, bytes([r.randrange(12)])))

    def arguments(self, depth, most=3):
        n = self.r.randrange(most + 1)
        return b"".join(self.value(depth - 1) for _ in range(n)) + push(n)

    def object(self, depth):
        r = self.r
        k = r.randrange(9)
        if k < 4:
            return self.text(r.choice(["obj", "list", "k1", "text", "Cls", "this", "_root", "_global", "a", "Sub"])) + act(0x1C)
        if k == 4:
            return self.make_list(depth)
        if k == 5:
            return self.make_object(depth)
        if k == 6:
            return self.arguments(depth, 2) + self.text(r.choice(["Array", "Object", "Number", "Boolean", "Color", "String", "Cls", "Sub"])) + act(0x40)
        if k == 7:
            return self.function(depth, "")
        return self.text(r.choice(PLACES)) + act(0x1C)

    def make_list(self, depth):
        n = self.r.randrange(5)
        return b"".join(self.value(depth - 1) for _ in range(n)) + push(n) + act(0x42)

    def make_object(self, depth):
        n = self.r.randrange(4)
        return b"".join(self.text(self.name()) + self.value(depth - 1) for _ in range(n)) + push(n) + act(0x43)

    def call(self, depth):
        r = self.r
        k = r.randrange(10)
        if k < 3:
            return self.arguments(depth) + self.list_object(depth) + self.text(r.choice(LIST_METHODS)) + act(0x52)
        if k < 6:
            return self.arguments(depth) + self.text_object(depth) + self.text(r.choice(TEXT_METHODS)) + act(0x52)
        if k == 6:
            return self.arguments(depth) + self.text(r.choice(["Math", "math"])) + act(0x1C) + self.text(r.choice(MATH)) + act(0x52)
        if k == 7:
            return self.arguments(depth) + self.text(r.choice(["f", "g", "say", "invoke", "Cls", "setInterval", "clearInterval", "ASSetPropFlags", "missing",
                                                       "_root.f", "k1.f", "obj.m"])) + act(0x3D)
        if k == 8 and r.random() < 0.15:
            given = self.function(depth, "") if r.random() < 0.7 else self.value(depth - 1)
            return given + self.text(self.name()) + push(2) + self.text("Object") + act(0x1C) + self.text("registerClass") + act(0x52)
        if k == 8:
            return self.arguments(depth) + self.object(depth) + self.text(r.choice(["m", "n", "toString", "valueOf", "setRGB", "getRGB", "f", "addProperty",
                                                                            "", "undefined", "gotoAndStop"])) + act(0x52)
        return self.arguments(depth) + self.text("Key") + act(0x1C) + self.text(r.choice(KEY)) + act(0x52)

    def list_object(self, depth):
        return self.make_list(depth) if self.r.random() < 0.4 else self.text("list") + act(0x1C)

    def text_object(self, depth):
        r = self.r
        k = r.randrange(3)
        if k == 0:
            return self.text("text") + act(0x1C)
        if k == 1:
            return self.value(depth - 1) + push(1) + self.text("String") + act(0x40)
        return self.text("String") + act(0x1C)

    def value(self, depth):
        """Actions that leave exactly one value on the stack."""
        r = self.r
        if depth <= 0:
            return self.literal() if r.random() < 0.6 else self.text(r.choice(NAMES + PLACES)) + act(0x1C)
        k = r.randrange(20)
        if k < 3:
            return self.literal()
        if k < 5:
            return self.text(r.choice(NAMES + PLACES)) + act(0x1C)
        if k < 9:
            return self.value(depth - 1) + self.value(depth - 1) + act(r.choice(TWO))
        if k == 9:
            return self.value(depth - 1) + act(r.choice(ONE))
        if k < 12:
            return self.object(depth) + self.text(r.choice(NAMES + ["0", "1", "2", "7", "length", "prototype", "__proto__", "__constructor__", "p"])) + act(0x4E)
        if k < 16:
            return self.call(depth)
        if k == 16:
            return self.object(depth)
        if k == 17:
            return self.value(depth - 1) + act(0x4C) + act(r.choice([0x47, 0x0C, 0x66]))
        if k == 18:
            return self.value(depth - 1) + act(0x87, bytes([r.randrange(12)]))
        return r.choice([lambda: act(0x34),
                         lambda: self.value(depth - 1) + self.value(depth - 1) + act(0x4D) + act(0x17),
                         lambda: self.value(depth - 1) + push(r.randrange(24)) + act(0x22),
                         # The engine works out the part and drops it; an object there would only get its number earlier.
                         lambda: self.text(r.choice(TEXTS)) + push(1) + push(2) + act(0x15),
                         lambda: self.value(depth - 1) + self.value(depth - 1) + act(0x29) + act(0x17),
                         ])()

    def function(self, depth, name):
        """A function in either form; unnamed it is a value, named with registers it stays on the stack too."""
        r = self.r
        self.inside += 1
        body = b"".join(self.statement(min(depth, 2) - 1) for _ in range(r.randrange(1, 4)))
        if r.random() < 0.7:
            body += self.value(1) + act(0x3E)
        self.inside -= 1
        args = [r.choice(["a", "b", "c", "x"]) for _ in range(r.randrange(3))]
        if r.random() < 0.5:
            data = name.encode() + b"\0" + struct.pack("<H", len(args))
            for a in args:
                data += a.encode() + b"\0"
            return act(0x9B, data + struct.pack("<H", len(body))) + body + (act(0x4C) + act(0x17) if not name else b"")
        flags = r.choice([0, 1, 2, 0x2A, 0x11, 0x41, 0x140, 0x1D5, 0x29])
        data = name.encode() + b"\0" + struct.pack("<HBH", len(args), r.randrange(4, 12), flags)
        for a in args:
            data += bytes([r.choice([0, 1, 2, 3, 4, 7, 11])]) + a.encode() + b"\0"
        return act(0x8E, data + struct.pack("<H", len(body))) + body + (act(0x17) if name else b"")

    def block(self, depth, most=3):
        return b"".join(self.statement(depth - 1) for _ in range(self.r.randrange(1, most + 1)))

    def class_of(self, depth):
        r = self.r
        name = r.choice(["Cls", "Sub"])
        out = self.function(depth, "")
        out = self.text(name) + out + act(0x1D)
        if name == "Sub" and r.random() < 0.8:
            out += self.text("Sub") + act(0x1C) + self.text("Cls") + act(0x1C) + act(0x69)
        for m in r.sample(["m", "n", "toString", "p"], r.randrange(1, 4)):
            out += self.text(name) + act(0x1C) + self.text("prototype") + act(0x4E) + self.text(m)
            out += (self.function(depth, "") if r.random() < 0.8 else self.value(1)) + act(0x4F)
        if r.random() < 0.5:
            out += (self.function(1, "") + self.function(1, "") + self.text(r.choice(["p", "q", "a"])) + push(3) + self.text(name) + act(0x1C)
                    + self.text("prototype") + act(0x4E) + self.text("addProperty") + act(0x52) + act(0x17))
        out += self.text(r.choice(["obj", "a"])) + self.arguments(1) + self.text(name) + act(0x40) + act(0x1D)
        return out

    def loop_over(self, depth):
        head = act(0x87, b"\0") + push((2, b"")) + act(0x49)
        body = self.text(self.name()) + push((4, b"\0")) + act(0x1D) + self.block(depth, 2)
        jump = len(head) + 5 + len(body) + 5
        over = self.r.choice([lambda: self.make_list(depth), lambda: self.make_object(depth),
                              lambda: self.text(self.r.choice(["this", "_root", "_global", "k1", "Key"])) + act(0x1C)])()
        return (over + act(0x55) + head + act(0x9D, struct.pack("<h", len(body) + 5)) + body
                + act(0x99, struct.pack("<h", -jump)))

    def loop_counted(self, depth):
        name = self.r.choice(["i", "j"]) + str(depth)
        start = self.text(name) + push(0) + act(0x1D)
        test = self.text(name) + act(0x1C) + push(self.r.randrange(1, 5)) + act(0x48) + act(0x12)
        body = self.block(depth, 2) + self.text(name) + self.text(name) + act(0x1C) + act(0x50) + act(0x1D)
        jump = len(test) + 5 + len(body) + 5
        return start + test + act(0x9D, struct.pack("<h", len(body) + 5)) + body + act(0x99, struct.pack("<h", -jump))

    def clip_action(self, depth):
        r = self.r
        return r.choice([
            lambda: act(r.choice([0x04, 0x05, 0x06, 0x07, 0x08, 0x09])),
            lambda: act(0x81, struct.pack("<H", r.randrange(400))),
            lambda: act(0x8C, r.choice(["start", "end", ""]).encode() + b"\0"),
            lambda: self.value(depth) + act(0x9E),
            lambda: self.value(depth) + act(0x9F, bytes([r.randrange(2)])),
            lambda: self.value(depth) + push(r.randrange(24)) + self.value(depth) + act(0x23),
            lambda: self.value(depth) + self.value(depth) + self.value(depth) + act(0x24),
            lambda: self.value(depth) + act(0x25),
            lambda: self.text(r.choice(["k1", "k1.k2", "missing"])) + act(0x1C) + push(0) + act(0x4D) + push(r.random() < 0.5) + act(0x4D) + act(0x27),
            lambda: push(1, 2.5, 30, 1e10) + push(True) + push(r.random() < 0.5) + self.text(r.choice(["k1", "/k1/k2"])) + act(0x27),
            lambda: act(0x28),
            lambda: act(0x83, r.choice(["FSCommand:quit", "http://x", "FSCommand", "fscommand:no"]).encode() + b"\0" + b"arg\0"),
            lambda: self.value(depth) + self.value(depth) + act(0x9A, b"\0"),
            lambda: act(0x8B, r.choice([b"\0", b"k1\0"])),
            lambda: act(r.choice([0x20, 0x31, 0x35, 0x37, 0x3A, 0x44, 0x45, 0x46, 0x54])),
            lambda: self.text(self.name()) + act(0x3B) + act(0x17),
            lambda: act(0x8A, b"\0\0\0"),
            lambda: self.value(depth) + push(1) + self.text("Color") + act(0x40) + act(0x87, b"\5") + act(0x17)
            + push(r.randrange(1 << 24)) + push(1) + push((4, b"\5")) + self.text("setRGB") + act(0x52) + act(0x17),
        ])()

    def statement(self, depth):
        """Actions that leave the stack as it was."""
        r = self.r
        k = r.randrange(24) if depth > 0 else r.randrange(11)
        if k < 4:
            return self.text(r.choice(NAMES)) + self.value(depth + 1) + act(0x1D)
        if k == 4:
            return self.text(r.choice(PLACES)) + self.value(depth) + act(0x1D)
        if k < 7:
            return self.value(depth + 1) + push(1) + self.text("say") + act(0x3D) + act(0x17)
        if k == 7:
            return self.text(self.name()) + self.value(depth) + act(0x3C)
        if k == 8:
            return self.text(self.name()) + act(0x41)
        if k == 9:
            return self.value(depth) + act(0x26)
        if k == 10:
            return self.clip_action(depth)
        if k < 13:
            return self.object(depth) + self.text(r.choice(NAMES + ["0", "1", "5", "length", "__proto__", "prototype", "p"])) + self.value(depth) + act(0x4F)
        if k < 15:
            yes, no = self.block(depth, 2), self.block(depth, 2)
            return (self.value(depth) + act(0x12) + act(0x9D, struct.pack("<h", len(yes) + 5)) + yes
                    + act(0x99, struct.pack("<h", len(no))) + no)
        if k == 15:
            return self.loop_over(depth)
        if k == 16:
            return self.loop_counted(depth)
        if k == 17:
            body = self.block(depth, 2)
            return self.object(depth) + act(0x94, struct.pack("<H", len(body))) + body
        if k == 18:
            return self.function(depth, r.choice(["f", "g", "Cls"]))
        if k == 19:
            return self.class_of(depth)
        if k == 20:
            return (push(r.choice([0, 40, 600])) + self.text(r.choice(["f", "m"])) + self.text(r.choice(["k1", "obj", "_root"])) + act(0x1C) + push(3)
                    + self.text("setInterval") + act(0x3D) + act(0x17))
        if k == 21 and self.inside:
            return self.value(depth) + act(0x3E)
        if k == 22:
            return self.text("list") + self.make_list(depth) + act(0x1D)
        if k == 23:
            return self.text("text") + self.value(1) + push(1) + self.text("String") + act(0x40) + act(0x1D)
        return self.call(depth) + act(0x17)

    def noise(self):
        """Actions with no regard for the stack; branches only go forward."""
        r = self.r
        out = []
        for _ in range(r.randrange(3, 25)):
            k = r.randrange(10)
            if k < 4:
                out.append(self.literal())
            elif k == 4:
                out.append(self.text(r.choice(NAMES + PLACES)))
            elif k == 5:
                out.append(act(r.choice([0x99, 0x9D]), struct.pack("<h", r.randrange(0, 12))))
            elif k == 6:
                out.append(push(r.randrange(4)))
            else:
                code = r.choice([c for c in range(1, 0x70) if c not in (0x27,)] + [0x9E, 0x87, 0x94, 0x9F, 0x9A])
                out.append(act(code, bytes([r.randrange(12), 0]) if code & 0x80 else b""))
        return b"".join(out)

    def script(self):
        r = self.r
        self.words = r.sample(NAMES + TEXTS, 12) if r.random() < 0.4 else []
        head = act(0x88, struct.pack("<H", len(self.words)) + b"".join(w.encode() + b"\0" for w in self.words)) if self.words else b""
        if r.random() < 0.15:
            return head + self.noise() + b"\0"
        return head + b"".join(self.statement(r.randrange(1, 4)) for _ in range(r.randrange(2, 8))) + b"\0"


def listener_case(r):
    """Scripts that hand objects to each other and to the key presses. An object nobody refers to any
    more hears nothing, so each key press shows which ones are left."""
    w = Writer(r)
    names = ["a", "b", "c", "d"]
    get = lambda name: push(name) + act(0x1C)
    call = lambda n, on, name: push(n) + get(on) + push(name) + act(0x52)
    nothing = lambda: push(r.choice([0, (2, b""), "gone"]))

    def one():
        x, y = r.choice(names), r.choice(names)
        k = r.randrange(16)
        if k < 4:
            made = push("id") + push(r.randrange(100)) + push("onKeyDown") + get("told") + push(2) + act(0x43)
            return push(x) + made + act(0x1D) + (get(x) + call(1, "Key", "addListener") + act(0x17) if r.random() < 0.8 else b"")
        if k < 6:
            return get(x) + push("link") + get(y) + act(0x4F)
        if k < 9:
            return push(x) + nothing() + act(0x1D)
        if k == 9:
            return get(x) + push("link") + nothing() + act(0x4F)
        if k == 10:
            return push("list") + (get(x) + get(y) + push(2) + act(0x42) if r.random() < 0.6 else nothing()) + act(0x1D)
        if k == 11:
            return get(x) + call(1, "Key", "removeListener") + act(0x17)
        if k == 12:
            return push("Cls") + w.function(0, "") + act(0x1D) + get("Cls") + push("prototype") + get(x) + act(0x4F)
        if k == 13:
            return push("Cls") + nothing() + act(0x1D)
        if k == 14:
            return (get(x) if r.random() < 0.6 else nothing()) + act(0x87, bytes([r.randrange(3)])) + act(0x17)
        if r.random() < 0.6:
            timer = get(x) + push(1000) + push("missing") + get("k1") + push(4) + push("setInterval") + act(0x3D)
            return push("timer") + timer + act(0x1D)
        return get("timer") + push(1) + push("clearInterval") + act(0x3D) + act(0x17)

    steps = []
    for _ in range(r.randrange(2, 7)):
        steps += [f"run 0 {(b''.join(one() for _ in range(r.randrange(2, 9))) + act(0)).hex()}", "key 65 1"]
    return steps + ["dump"]


def library_case(r):
    """Scripts that call the built-in objects the way menus do: with arguments of the expected kind, often
    just past an edge. Every result and every list or text afterwards is told."""
    w = Writer(r)
    whole = lambda: push(r.choice([r.randrange(-6, 9), r.randrange(-6, 9), r.choice(NUMBERS), (2, b""), (3, b"")]))
    word = lambda: push(r.choice(TEXTS if r.random() < 0.7 else WIDE))
    told = lambda actions: actions + push(1) + push("say") + act(0x3D) + act(0x17)
    given = lambda *kinds: b"".join(r.choice(kinds)() for _ in range(n)) + push(n)
    out = []
    for i in range(r.randrange(8, 20)):
        k, n = r.randrange(9) if i else 0, r.choice([0, 1, 1, 2, 2, 2, 3])
        if k == 0:
            size = r.randrange(1, 7) if i == 0 else r.randrange(7)
            out.append(push("list") + b"".join(r.choice([whole, word, w.literal])() for _ in range(size)) + push(size) + act(0x42) + act(0x1D))
        elif k < 4:
            name = r.choice(LIST_METHODS)
            args = given(whole, word)
            if name in ("slice", "splice") and n:
                # The C++ reads in front of the list for a start below 0, which leaves the whole script out.
                args = b"".join(whole() for _ in range(n - 1)) + push(r.randrange(7)) + push(n)
            # As text a list is only its number, so its items are joined.
            shown = lambda of: told(push(",") + push(1) + push(of) + act(0x1C) + push("join") + act(0x52))
            out.append(push("a") + args + push("list") + act(0x1C) + push(name) + act(0x52) + act(0x1D)
                       + told(push("a") + act(0x1C)) + shown("a") + shown("list"))
        elif k < 7:
            name = r.choice(TEXT_METHODS)
            args = given(word) if name in ("split", "concat", "indexOf", "lastIndexOf") else given(whole)
            of = push("String") + act(0x1C) if name == "fromCharCode" else word() + push(1) + push("String") + act(0x40)
            out.append(told(args + of + push(name) + act(0x52)))
        elif k == 7:
            out.append(told(given(lambda: push(r.choice(NUMBERS + [r.uniform(-9, 9)]))) + push("Math") + act(0x1C) + push(r.choice(MATH)) + act(0x52)))
        else:
            out.append(told(r.choice([whole, word, w.literal])() + r.choice([whole, word, w.literal])() + act(r.choice(TWO))))
    if r.random() < 0.5:
        ears = push("obj") + push("onKeyDown") + push("say") + act(0x1C) + push(1) + act(0x43) + act(0x1D)
        out.append(ears + (push("obj") + act(0x1C) + push(1) + push("Key") + act(0x1C) + push("addListener") + act(0x52) + act(0x17)) * r.randrange(1, 3))
    key = lambda name: told(push(r.choice([13, 65, 200])) + push(1) + push("Key") + act(0x1C) + push(name) + act(0x52))
    after = b"".join(key(name) for name in KEY[:3])
    return [f"run 0 {(b''.join(out) + act(0)).hex()}", f"key {r.choice([13, 65])} 1", f"run 0 {(after + act(0)).hex()}",
            f"key {r.choice([13, 65])} 0", f"run 0 {(after + act(0)).hex()}", "dump"]


def edge_cases():
    """Every math function and every action on two values, on every pair of edge values."""
    told = lambda actions: actions + push(1) + push("say") + act(0x3D) + act(0x17)
    math = [(name, push(2) + push("Math") + act(0x1C) + push(name) + act(0x52)) for name in MATH if name != "random"]
    two = [(f"{code:02x}", act(code)) for code in sorted(set(TWO))]
    out = []
    for name, ending in math + two:
        for n, x in enumerate(EDGES):
            steps = b"".join(told(push(y) + push(x) + ending) for y in EDGES if (name, x, y) != LIBRARY_ROUNDS)
            out.append((f"{name}.{n}", "bare", [f"run 0 {(steps + act(0)).hex()}"]))
    return out


def random_cases(first, last):
    """Cases `first` up to `last`: each depends only on its own number."""
    out = []
    for n in range(first, last):
        r = random.Random(SEED * 1000003 + n)
        if n % 8 == 7:
            out.append((f"r{n}", "drops", listener_case(r)))
            continue
        if n % 8 == 3:
            out.append((f"r{n}", "bare", library_case(r)))
            continue
        w = Writer(r)
        steps = [f"run {r.choice([0, 0, 0, 1, 2]) if i else 0} {w.script().hex()}" for i in range(r.randrange(1, 4))]
        steps += ["dump", "tick 0.5", "tick 1", "tick 1.05", "key 13 1", "key 65 0", "tick 3", "dump"]
        out.append((f"r{n}", r.choice(["bare", "lively"]), steps))
    return out


def movie_scripts(data):
    """(movie, scripts in file order) for every menu movie: class set-up scripts and frame scripts."""
    def tags(b, at, end):
        while at + 2 <= end:
            head = int.from_bytes(b[at:at + 2], "little")
            at += 2
            size = head & 63
            if size == 63:
                size = int.from_bytes(b[at:at + 4], "little")
                at += 4
            yield head >> 6, at, at + size
            at += size
            if head >> 6 == 0:
                return

    def walk(b, at, end, found):
        for tag, a, z in tags(b, at, end):
            if tag == 12:
                found.append(b[a:z])
            elif tag == 59:
                found.append(b[a + 2:z])
            elif tag == 39:
                walk(b, a + 4, z, found)

    movies = []
    for archive in MOVIES:
        with zipfile.ZipFile(data / archive) as z:
            for name in sorted(z.namelist()):
                if not name.lower().endswith(".swf"):
                    continue
                raw = z.read(name)
                b = zlib.decompress(raw[8:]) if raw[:3] == b"CWS" else raw[8:]
                found = []
                walk(b, (5 + 4 * (b[0] >> 3) + 7) // 8 + 4, len(b), found)
                if found:
                    movies.append((f"{pathlib.Path(archive).stem}:{name}", found))
    return movies


def movie_cases(data):
    return [(name.replace(" ", "_"), "movie", [f"run 0 {s.hex()}" for s in found] + ["dump", "calls", "dump"])
            for name, found in movie_scripts(data)]


BUILT = set()


def build_oracle(ctx):
    """Built once in each run: a program kept from an earlier run may be older than its source."""
    out = ctx.work / "flash-script-oracle"
    if out not in BUILT:
        ctx.cxx_compile([common.CHECKS / "cpp" / "flash_script.cpp", *[EXT / s for s in ENGINE]], FLAGS, out,
                        includes=[EXT, EXT / "gameswf", CODE], link=LINK)
        BUILT.add(out)
    return out


def build_blood(ctx, name, mutations=()):
    ws = ctx.workspace(name, mutations=[*mutations, *[(f"pkg/flash/script/{f}", a, b) for f, a, b in ORDER]],
                       programs=["check_flash_script"])
    # Beside the machine, so that it may list the machine's own fields.
    shutil.move(ws / "apps/check_flash_script/inside.blood", ws / "pkg/flash/script/inside.blood")
    return ctx.blood_build(ws, "check_flash_script.main", ctx.work / f"{name}-run")


def write_cases(path, cases):
    path.write_text("".join(f"case {n} {mode}\n" + "".join(s + "\n" for s in steps) + "end\n" for n, mode, steps in cases))


def read_answers(text):
    found, name, lines = {}, None, []
    for line in text.split("\n"):
        if name is None:
            if line.startswith("case "):
                name, lines = line[5:], []
        elif line == "done":
            found[name] = lines
            name = None
        else:
            lines.append(line)
    return found, name


def run_cpp(oracle, cases, path):
    write_cases(path, cases)
    r = subprocess.run([str(oracle), str(path)], capture_output=True, text=True, errors="surrogateescape")
    if r.returncode != 0:
        raise common.Failed(f"the C++ side ended {r.returncode}: {r.stderr[-300:]}")
    return read_answers(r.stdout)[0]


def run_blood(program, cases, path, seconds):
    """A case that stops the program or never ends answers so, and the rest still run."""
    found, left = {}, cases
    while left:
        write_cases(path, left)
        out = path.with_suffix(".out")
        why = "stopped the port"
        with open(out, "wb") as f, open(path.with_suffix(".err"), "wb") as err:
            try:
                subprocess.run([str(program), str(path)], stdout=f, stderr=err, timeout=seconds)
            except subprocess.TimeoutExpired:
                why = "never ends in the port"
        answers, broken = read_answers(out.read_text(errors="surrogateescape"))
        found.update(answers)
        if len(answers) == len(left):
            break
        name = broken or left[len(answers)][0]
        last = path.with_suffix(".err").read_text(errors="replace").strip().split("\n")
        found[name] = [f"{why}: {last[0][:300]}"]
        left = left[[c[0] for c in left].index(name) + 1:]
    return found


def without_skipped(cases, answers):
    """The cases the C++ finished, without the steps and calls it could not, and how many went."""
    kept, scripts, calls = [], 0, 0
    for name, mode, steps in cases:
        lines = answers[name]
        if lines and lines[-1] in ("crash", "endless", "refused"):
            scripts += 1
            continue
        steps_out = {int(x.split()[2]) for x in lines if x.startswith("skip step ")}
        calls_out = [x.split()[2] for x in lines if x.startswith("skip call ")]
        scripts += len(steps_out)
        calls += len(calls_out)
        answers[name] = [x for x in lines if not x.startswith("skip ")]
        kept.append((name, mode, [" ".join(["calls", *calls_out]) if s == "calls" else s for i, s in enumerate(steps) if i not in steps_out]))
    return kept, scripts, calls


# What the C++ answered, for the damaged copy's run of the same cases.
CPP_SIDE = {}


def compare(oracle, program, cases, folder, seconds):
    """(compared, left out scripts, left out calls, [(case, line number, C++ line, Blood line)])"""
    folder.mkdir(parents=True, exist_ok=True)
    key = (cases[0][0], len(cases))
    if key not in CPP_SIDE:
        cpp = run_cpp(oracle, cases, folder / "cpp.txt")
        CPP_SIDE[key] = (cpp, *without_skipped(cases, cpp))
    cpp, kept, scripts, calls = CPP_SIDE[key]
    blood = run_blood(program, kept, folder / "blood.txt", seconds)
    different = []
    for name, _, _ in kept:
        a, b = cpp[name], blood.get(name, ["no answer"])
        if a != b:
            at = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            different.append((name, at, a[at] if at < len(a) else "(ends)", b[at] if at < len(b) else "(ends)"))
    return len(kept), scripts, calls, different


def compare_many(oracle, program, parts, seconds):
    """`compare` for several (folder, cases) at a time, added up."""
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(lambda part: compare(oracle, program, part[1], part[0], seconds), parts))
    return *(sum(r[i] for r in results) for i in range(3)), [d for r in results for d in r[3]]


def random_row(ctx, oracle, program, tag, count=CASES):
    folder = ctx.work / f"flash-script{tag}"
    parts = [(folder / f"r{a}", random_cases(a, min(a + 500, count))) for a in range(0, count, 500)]
    compared, out, _, different = compare_many(oracle, program, parts, 60)
    note = f"seed {SEED}; {out:,} more that the C++ crashes on or never ends are left out"
    return compared, different, note


def edge_row(ctx, oracle, program, tag):
    cases = edge_cases()
    compared, out, _, different = compare_many(oracle, program, [(ctx.work / f"flash-script{tag}" / "edges", cases)], 60)
    note = (f"every math function and action on two values, each on {len(EDGES) ** 2:,} pairs; "
            f"left out: {out} the C++ crashes on, and pow(1e21, 10), which the C library rounds the other way")
    return compared * len(EDGES) - 1, different, note


def movie_row(ctx, oracle, program, tag):
    cases = movie_cases(ctx.data)
    scripts = sum(len(c[2]) - 3 for c in cases)
    parts = [(ctx.work / f"flash-script{tag}" / f"m{i}", [c]) for i, c in enumerate(cases)]
    _, out, calls, different = compare_many(oracle, program, parts, 600)
    note = (f"{len(cases)} movies; {out} scripts and {calls} function calls that the C++ crashes on or never ends without "
            f"the real game are left out")
    return scripts, different, note


def report(ctx, tag, kind, different):
    path = ctx.work / f"flash-script{tag}-{kind}-differences"
    path.write_text("".join(f"{n} line {at}\n  C++   {a[:2000]}\n  Blood {b[:2000]}\n" for n, at, a, b in different),
                    errors="surrogateescape")
    return f"; first of {len(different):,} in {path}: {different[0][0]}" if different else ""


def check(ctx, damaged):
    oracle = build_oracle(ctx)
    tag = "-damaged" if damaged else ""
    program = build_blood(ctx, f"flash-script{tag}", [DAMAGE] if damaged else [])
    compared, different, note = random_row(ctx, oracle, program, tag)
    rows = [common.Row(NAME, "random scripts", cases=compared, differences=len(different),
                       note=note + report(ctx, tag, "random", different))]
    compared, different, note = edge_row(ctx, oracle, program, tag)
    rows.append(common.Row(NAME, "values at the edges", cases=compared, differences=len(different),
                           note=note + report(ctx, tag, "edges", different)))
    if not all((ctx.data / m).is_file() for m in MOVIES):
        return rows + [common.Row(NAME, "menu movies", note=f"no menu movies under {ctx.data}")]
    scripts, different, note = movie_row(ctx, oracle, program, tag)
    return rows + [common.Row(NAME, "menu movies", cases=scripts, differences=len(different),
                              note=note + report(ctx, tag, "movies", different))]
