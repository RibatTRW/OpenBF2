#!/usr/bin/env python3
"""Let the C++ Linux client show Project Reality's own HUD pictures and Battlefield 2's menu text.

usage: prepare-pr-content.py GAME_DIR BF2_DIR

GAME_DIR holds mods/pr, already set up to mount Battlefield 2's menu archives in front of Project
Reality's. BF2_DIR holds mods/bf2. Both stay outside every repository. Running it again is safe.
"""
import pathlib
import shutil
import sys
import zipfile

LIST = "atlas/atlaslist.con"
ARCHIVE = "content/openbf2_menu_client.zip"


def child(folder, name):
    """Finds an entry whatever its letter case: the game's archives and folders come from Windows."""
    for entry in folder.iterdir():
        if entry.name.lower() == name.lower():
            return entry
    raise SystemExit(f"{folder} has no {name}")


def add_atlas_list(mod):
    # menu_server.zip names Project Reality's picture atlases, but its HUD scripts need engine
    # variables this client lacks, so that archive stays unmounted and only its list is taken over.
    with zipfile.ZipFile(mod / "content/menu_server.zip") as menu:
        listed = menu.read(LIST).decode("ascii").splitlines()
    # The client adds MemeAtlas.tai by itself only while no list names an atlas.
    lines = ['hudManager.addTextureAtlas "MemeAtlas.tai"', *(line for line in listed if line.strip())]
    with zipfile.ZipFile(mod / ARCHIVE, "w") as archive:
        archive.writestr(LIST, "\r\n".join(lines) + "\r\n")
    mounts = child(mod, "clientarchives.con")
    text = mounts.read_text("latin-1")
    line = f"fileManager.mountArchive {ARCHIVE} Menu"
    if line not in text:
        mounts.write_text(f"{line}\n{text}", "latin-1")
    return len(lines)


def add_bf2_text(game, bf2):
    source = child(child(child(child(bf2, "mods"), "bf2"), "localization"), "english")
    target = game / "mods/bf2/localization/english"
    target.mkdir(parents=True, exist_ok=True)
    files = [entry for entry in source.iterdir() if entry.suffix.lower() == ".utxt"]
    for entry in files:
        shutil.copyfile(entry, target / entry.name.lower())
    return len(files)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    game, bf2 = (pathlib.Path(argument) for argument in sys.argv[1:])
    print(f"{add_atlas_list(game / 'mods/pr')} picture atlases listed")
    print(f"{add_bf2_text(game, bf2)} text files added")


if __name__ == "__main__":
    main()
