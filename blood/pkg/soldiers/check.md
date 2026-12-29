# Checking `soldiers`

The package reads the game's soldiers, weapons and animations, works out bone matrices as the C++
client does, and gives skinned vertices and draws. It imports nothing but `std`.

## Using it

`load_set` and `act_out` in `show.blood` do all of this from a folder of files.

1. `new_library()`, then `read_holders` with the text of
   `objects/soldiers/common/animations/valueholders.inc`. One library serves the whole match.
2. For each script, load the files `animations_in(text)` names with `read_animation`, give them to
   `Library.add`, then call `read_moves(text)`. A soldier needs `animationsystem3p.inc` from the
   common folder and the one of his weapon; the player's own arms need the two `1p` ones. Call
   `settle_lengths` on every `Moves` once all are read.
3. `new_soldier(set, first_person, seed)` for each body. For every message from the server call
   `report`, and for every drawn frame `step` with the seconds since the last one.
4. For each draw of `read_skinned` or `read_weapon`, `palette` gives the matrices and `skin` the
   vertices, around the soldier's own place. Geometry 0 is what the player sees of himself and
   1 what others see; a kit's number picks its geometry. Skip kit and weapon when `armed` is false.
5. Turn third-person vertices by the soldier's yaw and move them to his place. First-person vertices
   are around the camera, which looks along z; the game draws them with a 0.82 rad vertical angle.

## Checks

From `blood/`, without any game file:

    blood check
    blood test

The tests use a small made-up soldier, `small.blood`. The matrices in it were written by the C++
client's own animation code.

With the game's archives unpacked into `<data>` in lower case (`objects/`, `factions/`, `common/`):

    BLOOD=<blood tool> python3 -B pkg/soldiers/check/check.py <data> <work>

`<work>` is a folder outside the repository. The command compiles the files of `Code/BF2/Animation`
together with `check/oracle.cpp`, builds the Blood program, gives both the same calls and compares
every matrix. It prints one line per check and leaves with 1 when one fails. It needs g++ on Linux
x86-64 and takes about eight seconds. Results on the gaza_2 data:

| Check | Poses | Numbers | Not bit-equal |
| --- | ---: | ---: | ---: |
| 20 animations at 10 times each | 200 | 248,000 | 0 |
| Mixes of up to six animations, fades, first bones | 400 | 512,000 | 0 |
| The upper body bent by 101 aims, standing, crouching and lying | 303 | 387,840 | 0 |
| 148 weapon scripts played with random moves, stances, shots and reloads | 59,200 | 70,272,000 | 0 |

The allowed difference is therefore none: one unequal bit fails the check. Zero and minus zero count
as equal.

The last line opens everything the two teams of gaza_2 can use: 13 skinned meshes, 80 weapons, 2
skeletons, 150 scripts and 3,078 animations. A refused file fails the check.

## Pictures

    <work>/check picture <data> <out.ppm> <body> <kit> <kit number> <weapon> <script> <pose> <seconds> <turn>
    <work>/check chase   (the same, from the C++ client's outside camera)
    <work>/check arms    <data> <out.ppm> <body> - 0 <weapon> <script> <pose> <seconds> 0

Poses are stand, walk, run, sprint, crouch, crouchwalk, prone, crawl, fire, reload, zoom and die.
`seconds` is how long the pose has lasted; `turn` 0 shows the soldier's back and 180 his face.
For the first soldier: body `objects/soldiers/pr_idf/meshes/pr_idf_soldier1.skinnedmesh`, kit
`objects/kits/idf/meshes/idf_kits_md.skinnedmesh` number 5 (gaza_2 uses the `_md` kits), weapon
`objects/weapons/handheld/idfrif_mtar21mepro/meshes/idfrif_mtar21mepro.bundledmesh`, script
`objects/weapons/handheld/idfrif_mtar21mars/animationsystem3p.inc`; `arms` takes the
`animationsystem1p.inc` of the weapon's own folder.

The painter in `picture.blood` is for looking at poses. It has one lamp and no normal maps; the
game's lighting belongs to the scene.

## The list of calls

`replay <data> <calls> <recorded>` runs a text file of calls and compares each `out` with the next
matrices in `<recorded>`, 16 floats per bone. `check/oracle.cpp` runs the same file through the C++
code and writes that recording. `i` and `j` number the systems in the order they were loaded.

| Call | Meaning |
| --- | --- |
| `ske <path>` | load the skeleton |
| `holders <path>`, `system <path>`, `ready` | load value holders and animation scripts, then start them |
| `anim <path> <loop> <first bone> <length>` | load one animation for `stage` |
| `rest` | put every bone in its resting place |
| `stage <weight> <a> <time a> <blend> <factor> <b> <time b>` | queue one animation, or two blended when `b` is not -1 |
| `settle <weight>` | set the fade used when the queue is worked off |
| `move i <dt> <x> <y> <z> <speed> <look x> <look y> <look z>` | how the soldier moves and turns |
| `pose i <stance>` | 0 stand, 1 crouch, 2 prone, 3 swim |
| `once i <message>`, `hold i <message>`, `release i <message>` | 1 fire, 2 reload, 4 aim, 8 change the rate of fire |
| `lead i j <pose too>`, `sync i j` | pass the body's state to the weapon, and its step to the weapon's |
| `play i <trigger> <alone>` | start a named trigger |
| `step i <dt>`, `apply i <late pass>` | move the clocks on, then queue what plays |
| `out` | work out and compare all bones |
| `aim <pitch> <stance>` | the same, with the upper body following an aim; the pitch is the bits of a 32-bit float in degrees |

## Making `small.blood` again

    python3 check/make_small.py files <folder>
    <work>/cpp/oracle <folder> <folder>/stages.txt <folder>/stages.txt.bin
    <work>/cpp/oracle <folder> <folder>/acts.txt <folder>/acts.txt.bin
    python3 check/make_small.py blood _ <folder> > small.blood

## Where this differs from the C++ client

- A dead soldier sinks into a lying pose within 0.7 seconds. The C++ client gives him to a ragdoll,
  which needs the world's collisions.
- Speed and direction come from the last two places, because the bridge sends none.
- The bridge does not say how far a soldier's body is turned away from his view, so the spine bends but
  does not twist, and the head does not look around.
- Sounds, muzzle flashes, seats in vehicles and hands that reach for a wheel are not here.
