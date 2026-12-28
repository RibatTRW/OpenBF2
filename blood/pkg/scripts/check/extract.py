#!/usr/bin/env python3
"""Lay out a level's script files as the engine sees them, so both readers can open them by virtual path.

Mounts what the mod's serverarchives.con and clientarchives.con list, then the level's zips. The first archive mounted wins a duplicate name (FileManager::open searches in mount
order). Names are lower case. Only script files are written; nothing here belongs in the repository.
"""
import os
import sys
import zipfile

SCRIPTS = (".con", ".tweak", ".inc", ".ai")


def mounts(listing):
    for line in listing.decode("latin-1").split("\n"):
        parts = line.split()
        if len(parts) == 3 and parts[0].lower() == "filemanager.mountarchive":
            yield parts[1].lower(), parts[2].lower()


def archives(mod, level):
    for list_name in ("serverarchives.con", "clientarchives.con"):
        with open(os.path.join(mod, list_name), "rb") as listing:
            for archive, prefix in mounts(listing.read()):
                yield os.path.join(mod, archive), prefix
    # A level mounts server.zip, what its ServerArchives.con names, client.zip, then what
    # ClientArchives.con names (GameLogic::load); either list may sit in either zip.
    level = level.lower()
    zips = []
    for name, list_name in (("server.zip", "serverarchives.con"), ("client.zip", "clientarchives.con")):
        zips.append(os.path.join(mod, "levels", level, name))
        yield zips[-1], "levels/" + level
        for archive_name, prefix in mounts(first_member(zips, list_name)):
            yield os.path.join(mod, archive_name), prefix


def first_member(paths, wanted):
    for path in paths:
        if os.path.exists(path):
            with zipfile.ZipFile(path) as archive:
                for name in archive.namelist():
                    if name.lower() == wanted:
                        return archive.read(name)
    return b""


def main(mod, level, out):
    seen = set()
    for path, prefix in archives(mod, level):
        if not os.path.exists(path):
            continue
        with zipfile.ZipFile(path) as archive:
            for name in archive.namelist():
                virtual = (prefix + "/" + name.replace("\\", "/")).lower()
                if not virtual.endswith(SCRIPTS) or virtual in seen or ".." in virtual.split("/"):
                    continue
                seen.add(virtual)
                target = os.path.join(out, virtual)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with open(target, "wb") as handle:
                    handle.write(archive.read(name))
    print(f"{len(seen)} script files")


if __name__ == "__main__":
    main(*sys.argv[1:4])
