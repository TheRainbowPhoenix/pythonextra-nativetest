/* Adapted from examples/timer/timer.cpp, Timer Example.
 * Copyright (c) 2000 KADAK Products Ltd., Vancouver, B.C., Canada.
 * All rights reserved. Use subject to the supplied KADAK software license.
 * The original PM_SHOW/PM_TIMER/PM_HIDE state machine is retained.
 */
#include <gui/peg/peg.hpp>

extern "C" void trace(const char *);

class TimerWin : public PegDecoratedWindow {
  public:
    explicit TimerWin(const PegRect &rect) : PegDecoratedWindow(rect, FF_THICK) {
        RemoveStatus(PSF_SIZEABLE);
        color = CYAN;
        SetColor(PCI_NORMAL, color);
    }

    SIGNED Message(const PegMessage &message) override {
        switch (message.wType) {
        case PM_SHOW:
            PegDecoratedWindow::Message(message);
            // The ClassPad port ticks PEG from PVOS cyclic mailbox messages.
            SetTimer(1, 1, 1);
            break;
        case PM_TIMER:
            if (color == RED) {
                color = GREEN;
            } else if (color == GREEN) {
                color = BLUE;
            } else {
                color = RED;
            }
            SetColor(PCI_NORMAL, color);
            Invalidate();
            Draw();
            trace(color == RED     ? "PEG timer red\n"
                  : color == GREEN ? "PEG timer green\n"
                                   : "PEG timer blue\n");
            break;
        case PM_HIDE:
            KillTimer(1);
            PegDecoratedWindow::Message(message);
            break;
        default:
            return PegDecoratedWindow::Message(message);
        }
        return 0;
    }

  private:
    COLORVAL color;
};

PegWindow *CreateTimerDemo(const PegRect &rect) {
    return new TimerWin(rect);
}
