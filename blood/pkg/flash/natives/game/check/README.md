# Game-offered Flash natives: C++ oracle and damage check

`../handlers.blood` and `../lists.blood` port the game-offered `dice` functions of
`SwiffPlayer.cpp` (profile, message handler, multiplay, player statistics, general, control and
audio settings, plus the nine list builders handed to the list owner). This folder checks them
against the C++ source.

- `cases.script` has one base call per offered function and per list branch, including the nine
  lists (`playerStats`, `wpstats`, `wpunlockstats`, `wpuunlockstats`, `profileSelection`,
  `unlockeq`, `dateOfBirth`, `uweapons` and `custats`). The production `General.getListEntries`
  belongs to the other package; the test drives these nine builders through a test-only route so
  the comparison does not shadow that owner.
- `gen_cases.py` expands `cases.script` into 100 seeded random argument sets per base call, cycles
  ten host states (`disc`, `online`, `create`, `select`, `unlock`, `fav`, `hist`, `mods`,
  `mod_at`) and varies list windows, team IDs, kit positions and selected equipment/unlocks.
- `cpp/oracle.cpp` drives the compiled `SwiffPlayer.cpp` natives with a scripted stand-in host. It
  logs the result, list contents (arrays, object fields sorted by name, narrow/wide strings and
  every host call) in the same encoding the Blood driver prints. `time()` is wrapped to the fixed
  clock used for the birth-year list, and settings interfaces are overridden out of line so the
  bot-setting calls are visible.
- `../game_tests.blood` has two paths for `F3 natives match the committed C++ fixture`: without
  `F3_SCRIPT` it checks the committed small fixture (`game_script.txt` / `game_fixture.txt`); with
  `F3_SCRIPT` set it runs that script through the Blood machine and writes `F3_OUT`.
- `build_oracle.sh OUT_DIR` builds the oracle (GCC on Linux; the command states its flags).
- `compare.py CPP_OUT BLOOD_OUT` normalizes number formatting and requires zero differing lines.
- `damage.py` mutates one real source line at a time in a scratch copy of each offered function and
  each public list row builder, requires the comparison test to compile and actually emit output,
  compares that output with the C++ oracle on the same case group, restores the source, and
  requires every target to be caught. State setters get a dependent read call in their group;
  `General.setEquipmentIndex` has no reader among these functions, so its dedicated state test
  catches the break; the two shipped audio setters are empty no-ops in the C++, so their dispatch
  registration line is broken instead.

Build the oracle and generate the random comparison script from the repository root:

```sh
blood/pkg/flash/natives/game/check/build_oracle.sh /tmp/f3-oracle
python3 blood/pkg/flash/natives/game/check/gen_cases.py > /tmp/f3-cases.script
/tmp/f3-oracle/oracle /tmp/f3-cases.script > /tmp/f3-cpp.out
```

Run the Blood driver from `blood/`, using absolute paths, and compare:

```sh
cd blood
F3_SCRIPT=/tmp/f3-cases.script F3_OUT=/tmp/f3-blood.out \
  blood test pkg/flash -k "F3 natives"
python3 pkg/flash/natives/game/check/compare.py /tmp/f3-cpp.out /tmp/f3-blood.out
```

Run the damage check against the same oracle:

```sh
ORACLE=/tmp/f3-oracle/oracle python3 pkg/flash/natives/game/check/damage.py
```
