"""Unpacks every collision mesh gaza_2 uses into a folder outside the repository and prints how many.

usage: unpack_meshes.py <game folder> <output folder>
"""
import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gaza import Game

game = Game(sys.argv[1])
_, wanted, missing = game.used_meshes()
for name in wanted:
    game.unpack_mesh(name, sys.argv[2])
if missing:
    print('named by a template but in no archive: ' + ', '.join(missing), file=sys.stderr)
print(len(wanted))
