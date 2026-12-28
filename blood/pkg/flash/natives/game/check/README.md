# Game-offered Flash natives: C++ oracle and damage check

`../handlers.blood` and `../lists.blood` port the game-offered `dice` functions of
`SwiffPlayer.cpp` (profile, message handler, multiplay, player statistics, general, control and
audio settings, plus `General.getListEntries`). This folder checks them against the C++ source.

- `cases.script` calls every offered function once and every list branch of
  `General.getListEntries` with fixed arguments.
- `cpp/oracle.cpp` drives the compiled `SwiffPlayer.cpp` natives with a scripted stand-in host. It
  logs the result and every host call in the same encoding the Blood driver prints.
- `../game_tests.blood` contains the test `F3 natives drive the scripted host like the C++ oracle`,
  which reads `F3_SCRIPT`, runs the same calls through the Blood machine, and writes `F3_OUT`.
- `build_oracle.sh OUT_DIR` builds the oracle (GCC on Linux; the command states its flags).
- `compare.py CPP_OUT BLOOD_OUT` normalizes number formatting and requires zero differing lines.
- `damage.py` replaces each offered function's body and each public list row builder with a
  constant answer, reruns its case, restores the source, and requires every break to be caught.

Build and run the oracle from the repository root:

```sh
blood/pkg/flash/natives/game/check/build_oracle.sh /tmp/f3-oracle
/tmp/f3-oracle/oracle blood/pkg/flash/natives/game/check/cases.script > /tmp/f3-cpp.out
```

Run the Blood driver from `blood/`, using absolute paths for `F3_SCRIPT` and `F3_OUT`:

```sh
cd blood
F3_SCRIPT=$PWD/pkg/flash/natives/game/check/cases.script F3_OUT=/tmp/f3-blood.out \
  blood test pkg/flash -k "F3 natives"
python3 pkg/flash/natives/game/check/compare.py /tmp/f3-cpp.out /tmp/f3-blood.out
CPP_OUT=/tmp/f3-cpp.out python3 pkg/flash/natives/game/check/damage.py
```
