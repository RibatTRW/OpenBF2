#!/usr/bin/env python3
"""Independent reference for pkg/archives: walks the mounted view the way
FileManager::mountArchive, FileManager::findArchives / open / fileExists and GameLogic::load
do (mount-key map sorted, oldest archive in the mount vector first, archives before loose
files), reads every file with Python's zipfile or the filesystem, and decodes .dds/.tga
headers and pixels. Loose lookups, listings and script reads cover the selected mod folder
first and, when it is not the bf2 folder itself, the sibling bf2 folder second, matching the
two ordered roots FileManager receives. The order is transcribed from
Code/BF2/IO/File/FileManager.cpp, not from the Blood package.

Subcommands:
  manifest MOD_ROOT EXPECTED_TSV TEXTURE_PATHS_TXT TEXTURE_EXPECTED_TSV SUMMARY_JSON
  damaged-selftest-zip SRC DST MODE        (truncate or corrupt a real archive copy)
"""
import hashlib
import json
import multiprocessing as mp
import os
import re
import struct
import sys
import zipfile


def lower_ascii(s: str) -> str:
    return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)


def norm_path(p: str) -> str:
    p = lower_ascii(p.replace("\\", "/"))
    return p[1:] if p.startswith("/") else p


def mount_key(p: str) -> str:
    k = norm_path(p)
    return k if k.endswith("/") or not k else k + "/"


def loose_resolve(root: str, rel_lower: str):
    cur = root
    for part in rel_lower.split("/"):
        if not part:
            continue
        direct = os.path.join(cur, part)
        if os.path.exists(direct):
            cur = direct
            continue
        try:
            names = os.listdir(cur)
        except OSError:
            return None
        hit = None
        for n in names:
            if lower_ascii(n) == part:
                hit = n
        if hit is None:
            return None
        nxt = os.path.join(cur, hit)
        if not os.path.exists(nxt):
            return None
        cur = nxt
    return cur


def base_root(root: str):
    norm = root.rstrip("/")
    parent, leaf = os.path.split(norm)
    if parent and lower_ascii(leaf) != "bf2":
        return os.path.join(parent, "bf2")
    return None


def ordered_roots(root: str):
    roots = [root]
    base = base_root(root)
    if base:
        roots.append(base)
    return roots


class Mounts:
    def __init__(self, root: str):
        self.root = root
        self.base = base_root(root)
        self.mounts = []  # (key, archive_abs_path, zipfile.ZipFile); append order is mount order
        self._index = {}

    def loose_resolve(self, rel_lower: str):
        found = loose_resolve(self.root, rel_lower)
        if found is None and self.base:
            found = loose_resolve(self.base, rel_lower)
        return found

    def mount(self, archive_rel: str, mount_path: str):
        actual = self.loose_resolve(norm_path(archive_rel))
        if actual is None:
            raise RuntimeError("archive missing: " + archive_rel)
        # FileManager::mountArchive refuses an archive already mounted at any mount point.
        for _k, have, _zf in self.mounts:
            if lower_ascii(have) == lower_ascii(actual):
                return None
        zf = zipfile.ZipFile(actual)
        self.mounts.append((mount_key(mount_path), actual, zf))
        return zf

    def index_for(self, zf):
        idx = self._index.get(id(zf))
        if idx is None:
            idx = {}
            for info in zf.infolist():
                if info.is_dir():
                    continue
                name = lower_ascii(info.filename)
                if not name or name[-1] in "\\/":
                    continue
                if name not in idx:  # ZipArchive::readEntries: first duplicate wins
                    idx[name] = info
            self._index[id(zf)] = idx
        return idx

    def archive_lookup(self, game_path: str):
        """FileManager::open read path: findArchives picks the first sorted mount key that
        prefixes the path, then the archive vector is scanned in mount order (oldest first)."""
        p = norm_path(game_path)
        keys = sorted({key for key, _a, _zf in self.mounts if p.startswith(key)})
        if not keys:
            return None
        key = keys[0]
        stripped = p[len(key):]
        for mkey, archive, zf in self.mounts:
            if mkey != key:
                continue
            info = self.index_for(zf).get(stripped)
            if info is not None:
                return archive, info
        return None

    def read_bytes(self, game_path: str):
        hit = self.archive_lookup(game_path)
        if hit is not None:
            archive, info = hit
            with zipfile.ZipFile(archive) as zf:
                return zf.read(info)
        p = norm_path(game_path)
        loose = self.loose_resolve(p)
        if loose is None:
            raise FileNotFoundError(game_path)
        with open(loose, "rb") as f:
            return f.read()

    def exists(self, game_path: str) -> bool:
        p = norm_path(game_path)
        if self.archive_lookup(p) is not None:
            return True
        return self.loose_resolve(p) is not None


def run_script(m: Mounts, script_path: str):
    try:
        # FileManager opens the script through the same archives-then-loose lookup.
        actual = m.read_bytes(script_path).decode("utf-8", "replace")
    except FileNotFoundError:
        return
    variables = {}
    conds = []  # [parent_active, taken]
    for raw in actual.splitlines():
        line = raw.strip()
        if not line:
            continue
        low = lower_ascii(line)
        if low.startswith("rem ") or low == "rem":
            continue
        toks = [t.strip('"') for t in line.split(" ") if t]
        if not toks:
            continue
        head = lower_ascii(toks[0])
        active = conds[-1][0] if conds else True
        if head == "if":
            cond = False
            if active and len(toks) >= 4 and lower_ascii(toks[2]) == "==":
                have = variables.get(lower_ascii(toks[1]), "")
                try:
                    cond = int(have) == int(toks[3])
                except ValueError:
                    cond = False
            conds.append([active and cond, cond, active])
            continue
        if head == "else":
            if conds:
                frame = conds[-1]
                conds[-1] = [frame[2] and not frame[1], True, frame[2]]
            continue
        if head == "endif":
            if conds:
                conds.pop()
            continue
        if not active:
            continue
        if len(toks) >= 2 and head.startswith("filemanager."):
            method = head[len("filemanager."):]
            if method == "fileexists" and len(toks) >= 4:
                variables[lower_ascii(toks[-1])] = "1" if m.exists(toks[1]) else "0"
            elif method == "mountarchive" and len(toks) >= 3:
                if m.loose_resolve(norm_path(toks[1])) is None:
                    continue
                m.mount(toks[1], toks[2])


def open_mod(root: str) -> Mounts:
    m = Mounts(root)
    run_script(m, "serverarchives.con")
    run_script(m, "clientarchives.con")
    return m


def mount_level(m: Mounts, level_path: str):
    lp = norm_path(level_path).rstrip("/")
    key = mount_key(lp)
    m.mount(lp + "/server.zip", lp)
    run_script(m, key + "serverarchives.con")
    m.mount(lp + "/client.zip", lp)
    run_script(m, key + "clientarchives.con")


def build_view(root: str):
    """Return (mounts, view) with view[path] = ('zip', archive_path, member) or ('loose', abs)."""
    m = open_mod(root)
    mount_level(m, "Levels/gaza_2")
    view = {}
    candidates = set()
    for key, _archive, zf in m.mounts:
        for name in m.index_for(zf):
            candidates.add(key + name)
    # Resolve every archive-provided path through FileManager's directory/key rule.
    for p in candidates:
        hit = m.archive_lookup(p)
        if hit is not None:
            archive, info = hit
            view[p] = ("zip", archive, info.filename)
    # Loose files fill paths the archives did not answer; the selected mod wins over base.
    for walk_root in ordered_roots(root):
        if not os.path.isdir(walk_root):
            continue
        for dirpath, _dirnames, filenames in os.walk(walk_root):
            rel = os.path.relpath(dirpath, walk_root).replace(os.sep, "/")
            prefix = "" if rel == "." else rel.lower() + "/"
            for fn in filenames:
                p = prefix + lower_ascii(fn)
                if p not in view:
                    view[p] = ("loose", os.path.join(dirpath, fn))
    return m, view


def _hash_task(task):
    kind, archive, member, path = task
    if kind == "zip":
        with zipfile.ZipFile(archive) as zf:
            data = zf.read(member)
    else:
        with open(path, "rb") as f:
            data = f.read()
    return path, len(data), hashlib.sha256(data).hexdigest()


def hash_manifest(view):
    by_archive = {}
    loose_tasks = []
    tasks = []
    for p in sorted(view):
        src = view[p]
        if src[0] == "zip":
            by_archive.setdefault(src[1], []).append((p, src[2]))
        else:
            loose_tasks.append(("loose", "", "", p, src[1]))
    # chunks per archive for parallel zip opens
    work = []
    chunk = 150
    for archive, items in by_archive.items():
        for i in range(0, len(items), chunk):
            part = items[i:i + chunk]
            work.append([("zip", archive, mem, p, "") for p, mem in part])
    if loose_tasks:
        work.append(loose_tasks)
    lines = []
    if len(work) == 1:
        groups = [work[0]]
    else:
        # pool imap over individual tasks would reopen zips; map chunks instead
        groups = work
    total = 0
    results = []
    if len(groups) > 1:
        with mp.Pool(processes=8) as pool:
            for res in pool.imap_unordered(_hash_chunk, groups):
                results.extend(res)
    else:
        results = _hash_chunk(groups[0]) if groups else []
    return results


def _hash_chunk(group):
    out = []
    zip_cache = {}
    for task in group:
        kind, archive, member, path, real = task
        if kind == "zip":
            zf = zip_cache.get(archive)
            if zf is None:
                zf = zipfile.ZipFile(archive)
                zip_cache[archive] = zf
            data = zf.read(member)
        else:
            with open(real, "rb") as f:
                data = f.read()
        out.append((path, len(data), hashlib.sha256(data).hexdigest()))
    for zf in zip_cache.values():
        zf.close()
    return out


# ---- texture decoding (independent implementation) ----

def mask_channel(v, mask):
    if mask == 0:
        return 0
    shift = (mask & -mask).bit_length() - 1
    width = 32 - ((mask & 0xFFFFFFFF).bit_length() - 1) - shift if mask else 0
    # width = mask.bit_length - shift
    width = mask.bit_length() - shift
    if width <= 0 or width > 31:
        return 0
    maxv = (1 << width) - 1
    c = (v & mask) >> shift
    return (c * 255 + maxv // 2) // maxv


def u16(d, o):
    return d[o] | (d[o + 1] << 8)


def u32(d, o):
    return d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | (d[o + 3] << 24)


def parse_dds(d):
    if len(d) < 128 or d[:4] != b"DDS ":
        raise ValueError("bad DDS signature/size")
    if u32(d, 4) != 124:
        raise ValueError("bad DDS header size")
    flags = u32(d, 8)
    height = u32(d, 12)
    width = u32(d, 16)
    mip_header = u32(d, 28)
    pf_size = u32(d, 76)
    pf_flags = u32(d, 80)
    fourcc = d[84:88]
    bits = u32(d, 88)
    rm, gm, bm, am = u32(d, 92), u32(d, 96), u32(d, 100), u32(d, 104)
    if pf_size != 32:
        raise ValueError("bad pixel format size")
    if width == 0 or height == 0 or width > 65536 or height > 65536:
        raise ValueError("bad dimensions")
    mip_n = mip_header if ((flags & 0x20000) and mip_header > 0) else 1
    if mip_n > 20:
        raise ValueError("unreasonable mip count")
    if pf_flags & 0x4:
        if fourcc == b"DXT1":
            fmt, block = "bc1", 8
        elif fourcc == b"DXT3":
            fmt, block = "bc2", 16
        elif fourcc == b"DXT5":
            fmt, block = "bc3", 16
        else:
            raise ValueError("unsupported fourcc")
        w, h = width, height
        offs, total = [], 0
        for _ in range(mip_n):
            offs.append(total)
            total += ((w + 3) // 4) * ((h + 3) // 4) * block
            w, h = max(w // 2, 1), max(h // 2, 1)
        if len(d) - 128 < total:
            raise ValueError("payload cut off")
        return width, height, fmt, offs, d[128:128 + total]
    elif pf_flags & 0x60:
        rgb_bits = 32 if bits == 0 else bits
        if rgb_bits not in (8, 16, 24, 32):
            raise ValueError("unsupported uncompressed pixel size")
        step = rgb_bits // 8
        grey = rm == 0 and gm == 0 and bm == 0
        w, h = width, height
        at = 128
        offs, out = [], bytearray()
        for _ in range(mip_n):
            offs.append(len(out))
            raw_len = w * h * step
            if at + raw_len > len(d):
                raise ValueError("payload cut off")
            for i in range(w * h):
                o = at + i * step
                v = int.from_bytes(d[o:o + step], "little")
                if grey:
                    g = v & 0xFF
                    out += bytes((g, g, g, mask_channel(v, am) if am else 255))
                else:
                    out += bytes((mask_channel(v, rm), mask_channel(v, gm), mask_channel(v, bm),
                                  mask_channel(v, am) if am else 255))
            at += raw_len
            w, h = max(w // 2, 1), max(h // 2, 1)
        return width, height, "rgba8", offs, bytes(out)
    raise ValueError("unsupported pixel format")


def tga_px(data, at, bpp):
    if at + bpp > len(data):
        raise ValueError("TGA pixel data cut off")
    if bpp == 4:
        return (data[at + 2], data[at + 1], data[at], data[at + 3])
    if bpp == 3:
        return (data[at + 2], data[at + 1], data[at], 255)
    if bpp == 2:
        v = data[at] | (data[at + 1] << 8)
        return (((v >> 10) & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, (v & 31) * 255 // 31, 255)
    return (data[at], data[at], data[at], 255)


def parse_tga(d):
    if len(d) < 18:
        raise ValueError("TGA header short")
    id_len, cmap_type, img_type = d[0], d[1], d[2]
    cmap_first, cmap_len, cmap_bits = u16(d, 3), u16(d, 5), d[7]
    width, height = u16(d, 12), u16(d, 14)
    depth, desc = d[16], d[17]
    if width == 0 or height == 0:
        raise ValueError("bad TGA dimensions")
    if depth not in (8, 15, 16, 24, 32):
        raise ValueError("unsupported TGA depth")
    bpp = (depth + 7) // 8
    cmap_bytes = cmap_len * ((cmap_bits + 7) // 8) if cmap_type == 1 else 0
    cmap_off = 18 + id_len
    data_off = cmap_off + cmap_bytes
    if data_off > len(d):
        raise ValueError("TGA header/cmap cut off")
    total = width * height
    is_rle = img_type in (9, 10, 11)
    is_mapped = img_type in (1, 9)
    if not (is_rle or img_type in (1, 2, 3)):
        raise ValueError("unsupported TGA type")
    pos = data_off

    def read_one():
        nonlocal pos
        if is_mapped:
            if bpp == 1:
                if pos >= len(d):
                    raise ValueError("TGA pixel data cut off")
                idx = d[pos]
            elif bpp == 2:
                if pos + 2 > len(d):
                    raise ValueError("TGA pixel data cut off")
                idx = u16(d, pos)
            else:
                raise ValueError("bad colormap index size")
            pos += bpp
            step = (cmap_bits + 7) // 8
            rel = idx - cmap_first if idx >= cmap_first else idx
            if rel >= cmap_len:
                raise ValueError("colormap index out of range")
            at = cmap_off + rel * step
            if at + step > len(d):
                raise ValueError("colormap cut off")
            return tga_px(d, at, step)
        p = tga_px(d, pos, bpp)
        pos += bpp
        return p

    out = bytearray()
    done = 0
    while done < total:
        if is_rle:
            if pos >= len(d):
                raise ValueError("TGA RLE cut off")
            ctl = d[pos]
            pos += 1
            n = (ctl & 0x7F) + 1
            if ctl & 0x80:
                one = read_one()
                for _ in range(n):
                    if done < total:
                        out += bytes(one)
                        done += 1
            else:
                for _ in range(n):
                    if done < total:
                        out += bytes(read_one())
                        done += 1
        else:
            out += bytes(read_one())
            done += 1
    top_down = (desc & 0x20) != 0
    rtl = (desc & 0x10) != 0
    final = bytearray()
    for row in range(height):
        src_row = row if top_down else height - 1 - row
        for col in range(width):
            src_col = width - 1 - col if rtl else col
            o = (src_row * width + src_col) * 4
            final += out[o:o + 4]
    return width, height, "rgba8", [0], bytes(final)


def decode_texture(path, src):
    if src[0] == "zip":
        with zipfile.ZipFile(src[1]) as zf:
            data = zf.read(src[2])
    else:
        with open(src[1], "rb") as f:
            data = f.read()
    low = lower_ascii(path)
    if low.endswith(".dds"):
        return parse_dds(data)
    if low.endswith(".tga"):
        return parse_tga(data)
    raise ValueError("not dds/tga")


def _root_file(root, rel):
    for r in ordered_roots(root):
        found = loose_resolve(r, lower_ascii(rel))
        if found is not None:
            return found
    return os.path.join(root, rel)


def texture_paths(view, root):
    refs = set()
    pat = re.compile(rb"[A-Za-z0-9_./\\-]+\.(?:dds|tga)", re.I)
    for zn in ("levels/gaza_2/server.zip", "levels/gaza_2/objects_server.zip",
               "levels/gaza_2/client.zip", "levels/gaza_2/objects_client.zip"):
        with zipfile.ZipFile(_root_file(root, zn)) as zf:
            for info in zf.infolist():
                d = zf.read(info)
                for m in pat.findall(d):
                    s = m.decode("latin1").replace("\\", "/").lower()
                    for pre in ("levels/", "objects/", "common/", "menu/", "fonts/", "shaders/"):
                        k = s.find(pre)
                        if k >= 0:
                            s = s[k:]
                            break
                    refs.add(s)
    used = set()
    for s in refs:
        if s.endswith((".dds", ".tga")) and s in view:
            used.add(s)
    for zn, key in (("levels/gaza_2/client.zip", "levels/gaza_2/"),
                    ("levels/gaza_2/objects_client.zip", "objects/")):
        with zipfile.ZipFile(_root_file(root, zn)) as zf:
            for info in zf.infolist():
                n = lower_ascii(info.filename)
                if not info.is_dir() and n.endswith((".dds", ".tga")):
                    used.add(key + n)
    return sorted(used)


def main():
    cmd = sys.argv[1]
    if cmd == "manifest":
        mod_root, expected_tsv, tex_paths_txt, tex_expected_tsv, summary_json = sys.argv[2:7]
        _m, view = build_view(mod_root)
        results = hash_manifest(view)
        results.sort()
        total = 0
        with open(expected_tsv, "w", encoding="utf-8") as out:
            for p, size, digest in results:
                total += size
                out.write(f"{p}\t{size}\t{digest}\n")
        paths = texture_paths(view, mod_root)
        with open(tex_paths_txt, "w", encoding="utf-8") as out:
            for p in paths:
                out.write(p + "\n")
        tex_formats = {}
        tex_errors = []
        with open(tex_expected_tsv, "w", encoding="utf-8") as out:
            for p in paths:
                try:
                    w, h, fmt, offs, payload = decode_texture(p, view[p])
                    tex_formats[fmt] = tex_formats.get(fmt, 0) + 1
                    off_s = ",".join(str(o) for o in offs)
                    out.write(f"{p}\t{w}\t{h}\t{fmt}\t{off_s}\t{len(payload)}\t{hashlib.sha256(payload).hexdigest()}\n")
                except Exception as e:
                    tex_errors.append((p, str(e)))
                    out.write(f"{p}\tERROR\t{e}\n")
        with open(summary_json, "w", encoding="utf-8") as out:
            json.dump({
                "files": len(results), "bytes": total,
                "mounted_archives": len(view),
                "textures": len(paths), "texture_formats": tex_formats,
                "texture_errors": tex_errors,
                "dds": sum(1 for p in paths if p.endswith(".dds")),
                "tga": sum(1 for p in paths if p.endswith(".tga")),
            }, out)
    elif cmd == "damage-copy":
        src, dst, mode = sys.argv[2:5]
        data = bytearray(open(src, "rb").read())
        if mode == "truncate":
            data = data[: len(data) * 60 // 100]
        elif mode == "corrupt":
            with zipfile.ZipFile(src) as zf:
                info = next(i for i in zf.infolist() if not i.is_dir() and i.compress_type == 8 and i.compress_size > 32)
            with open(src, "rb") as f:
                f.seek(info.header_offset)
                lh = f.read(30)
            nlen = u16(lh, 26)
            elen = u16(lh, 28)
            at = info.header_offset + 30 + nlen + elen + info.compress_size // 2
            data[at] ^= 0xFF
        else:
            raise SystemExit("unknown damage mode")
        open(dst, "wb").write(data)
    else:
        raise SystemExit("unknown command")


if __name__ == "__main__":
    main()
