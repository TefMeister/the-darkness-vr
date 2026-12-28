"""dk_tabs.py -- the stick presses open no wheel (DRK-085) and the journal opens on the tab it was closed on (DRK-087)
(2026-12-28, port b138; pretend headset, a level, VR Bench on). About a minute and a half.

    python dk_tabs.py            all of it
    python dk_tabs.py turn       only: which control turns the journal's pages

  1  each stick clicked in for 0.6 s: wheel.opens does not move; B held: it goes up by one
  2  either stick, left and right, turns a page
  3  the game's own choice (journal.remember 0): closed on each tab, opened again; printed next to what the reading expects
  4  ours: the same, twice a tab: the tab it was closed on
PASS / FAIL per line, FAILS=n at the end. The controllers are freed, the journal closed, journal.remember back on 1."""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import vb_input as I  # noqa: E402
import vb_settings as S  # noqa: E402

REWRITE_S = 0.05
CLICK_S, B_S, REST_S = 0.6, 0.6, 0.6
TAP_S = 0.12                     # the menu button: a tap opens and closes the journal
PAGE_WAIT_S, CLOSED_S = 4.0, 1.5
ITEMS, MAP, DARK = 1, 2, 3
NAME = {0: "none", ITEMS: "INVENTORY", MAP: "MAP", DARK: "DARKNESS"}
GAMES_CHOICE = {ITEMS: ITEMS, MAP: ITEMS, DARK: DARK}     # the reading, 2026-12-28
RIGHT, LEFT = [0.20, 1.30, -0.35], [-0.20, 1.30, -0.35]
g_fails = 0


def check(ok, what):
    global g_fails
    g_fails += 0 if ok else 1
    print("    %s %s" % ("PASS" if ok else "FAIL", what), flush=True)
    return ok


def hold(secs, right=None, left=None):
    pr, pl = I.pose_from_ypr(RIGHT, 0.0, 0.0), I.pose_from_ypr(LEFT, 0.0, 0.0)
    end = time.time() + secs
    while True:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, **(right or {}))
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, **(left or {}))
        I.write(inp)
        if time.time() >= end:
            return
        time.sleep(REWRITE_S)


def page():
    return int(K.num("journal.last"))


def menu_tap():
    hold(TAP_S, left={"menu": True})
    hold(0.1)


def is_open():
    a = K.num("touch.steps")
    time.sleep(0.4)
    return K.num("touch.steps") == a          # the hands' step stands still while the journal is up


def open_it():
    before = K.num("journal.opened")
    menu_tap()
    end = time.time() + PAGE_WAIT_S
    while time.time() < end and K.num("journal.opened") == before:
        time.sleep(0.1)
    time.sleep(1.0)
    return page() if K.num("journal.opened") > before else -1


def close_it():
    menu_tap()
    time.sleep(CLOSED_S)


def turn(x, hand="left"):
    """one page along with a stick, the way a player does it (the D-pad pressed over the bridge turned nothing, 2026-12-28)"""
    hold(0.2, **{hand: {"stick": (float(x), 0.0)}})
    hold(0.8)
    return page()


def go(tab):
    for _ in range(3):
        if page() == tab:
            return True
        turn(1 if tab > page() else -1)
    return page() == tab


def sticks():
    print("DRK-085: the stick presses", flush=True)
    hold(REST_S)
    was = K.num("wheel.opens")
    hold(CLICK_S, right={"stick_click": True}); hold(REST_S)
    check(K.num("wheel.opens") == was, "right stick clicked in: no wheel")
    hold(CLICK_S, left={"stick_click": True}); hold(REST_S)
    check(K.num("wheel.opens") == was, "left stick clicked in: no wheel")
    hold(B_S, right={"b": True}); hold(REST_S)
    check(K.num("wheel.opens") == was + 1, "B held: the wheel opens (%s)" % K.vals("wheel.text")["wheel.text"])


def turns():
    print("which control turns a page", flush=True)
    first = open_it()
    if not check(first in (ITEMS, MAP, DARK), "the journal opens by the menu button: %s" % NAME.get(first, "not at all")):
        return False
    for hand in ("left", "right"):
        go(MAP)
        a = turn(1, hand)
        go(MAP)
        z = turn(-1, hand)
        check(a == DARK and z == ITEMS, "the %s stick from MAP: right -> %s, left -> %s" % (hand, NAME[a], NAME[z]))
    close_it()
    return True


def reopen(tab, want, who):
    if open_it() < 0:
        return check(False, "%s: the journal did not open" % who)
    if not go(tab):
        close_it()
        return check(False, "%s: %s was not reached (%s)" % (who, NAME[tab], NAME[page()]))
    close_it()
    got = open_it()
    close_it()
    return check(got == want, "%s: closed on %s, opens on %s (wanted %s)" % (who, NAME[tab], NAME.get(got, "nothing"), NAME[want]))


def main(argv):
    if not K.in_level(60):
        sys.exit("not in a level")
    try:
        if "turn" not in argv:
            sticks()
        if turns() and "turn" not in argv:
            print("DRK-087: the game's own choice", flush=True)
            K.put("journal.remember", 0)
            for tab in (ITEMS, MAP, DARK):
                reopen(tab, GAMES_CHOICE[tab], "game")
            print("DRK-087: ours", flush=True)
            K.put("journal.remember", 1)
            for tab in (MAP, ITEMS, DARK, MAP, DARK, ITEMS):
                reopen(tab, tab, "ours")
            print("    %s" % K.vals("journal.text", "journal.opened", "journal.swapped"), flush=True)
        if is_open():
            close_it()
        check(not is_open(), "back in the level")
    finally:
        K.say("journal.remember", 1)
        K.hang_up()
        I.write(I.Input().clear())
    print("FAILS=%d" % g_fails, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
