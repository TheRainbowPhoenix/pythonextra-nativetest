"""PythonExtra native-gint touchscreen diagnostic for rush7002/ExQlem."""
from gint import *

def clear():
    dclear(C_WHITE)
    dtext(2, 2, C_BLACK, "Touch: draw | EXE: clear | Clear: quit")

clear()
dupdate()
x = y = -1
while True:
    ev = pollevent()
    while ev.type != KEYEV_NONE:
        if ev.type == KEYEV_DOWN and ev.key == KEY_CLEAR:
            raise SystemExit
        if ev.type == KEYEV_DOWN and ev.key == KEY_EXE:
            clear()
            x = y = -1
        if ev.type == KEYEV_TOUCH_DOWN:
            x, y = ev.x, ev.y
            dpixel(x, y, C_BLACK)
        if ev.type == KEYEV_TOUCH_DRAG:
            if x >= 0 and y >= 0:
                dline(x, y, ev.x, ev.y, C_BLACK)
            x, y = ev.x, ev.y
        if ev.type == KEYEV_TOUCH_UP:
            x = y = -1
        ev = pollevent()
    dupdate()
