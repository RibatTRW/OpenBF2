"""The screen display is drawn anew rather than copied from the game's menus, so there is no C++ to follow."""
from parts import tests

NAME = "hud"
DAMAGE = ("pkg/hud/view.blood", "held(state.own.health, 0.0, 9999.0)", "held(state.own.health + 1.0, 0.0, 9999.0)")


def check(ctx, damaged):
    return [tests.run(ctx, NAME, "pkg/hud", DAMAGE if damaged else None,
                      "drawn anew, no C++ counterpart; time includes building the tests", data=True)]
