#include <gui/peg/cpdialog.hpp>

extern PegFont StockFont1;
extern "C" void trace(const char *);

namespace {
constexpr WORD DialogAccept = 1002;
constexpr WORD DialogCancel = 1003;
constexpr WORD SetupNext = FIRST_USER_MESSAGE + 1;
constexpr WORD ChoiceBase = 120;
#include "cppeg_radio.inc"

PegBitmap radioImages[] = {
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(radioOff)},
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(radioOn)},
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(radioDisabledOff)},
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(radioDisabledOn)},
};

void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

bool Activated(PegThing &thing, const PegMessage &message) {
    return (message.wType == PM_LBUTTONUP && thing.StatusIs(PSF_OWNS_POINTER) &&
            thing.mReal.Contains(message.Point)) ||
           (message.wType == PM_KEY && message.iData == 13);
}

void Label(PegThing &thing, const TCHAR *text, PegFont *font, SIGNED left, bool enabled) {
    PegColor color(enabled ? BLACK : 0x8410, WHITE, CF_NONE);
    SIGNED top = thing.mReal.wTop + (thing.mReal.Height() - thing.TextHeight(text, font)) / 2;
    thing.DrawText({left, top}, text, color, font);
}
} // namespace

PegPrompt::PegPrompt(const PegRect &rect, const TCHAR *text, WORD id)
    : PegThing(rect, id, FF_NONE), text_(text) {
    Type(TYPE_PROMPT);
    RemoveStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}

void PegPrompt::Draw() {
    BeginDraw();
    Label(*this, text_, &StockFont1, mReal.wLeft, true);
    EndDraw();
}

PegRadioButton::PegRadioButton(const PegRect &rect, const TCHAR *text, WORD id, bool selected)
    : PegTextButton(rect, text, id, AF_ENABLED | AF_TRANSPARENT), selected_(selected) {
    Type(TYPE_RADIOBUTTON);
    AddStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
    SetSignals(SIGMASK(PSF_DOT_ON) | SIGMASK(PSF_DOT_OFF));
}

bool PegRadioButton::IsSelected() const {
    return selected_;
}

void PegRadioButton::SetSelected(bool selected) {
    if (selected == selected_) {
        return;
    }
    if (selected && Parent()) {
        for (auto *sibling = Parent()->First(); sibling; sibling = sibling->Next()) {
            if (sibling != this && sibling->Type() == TYPE_RADIOBUTTON) {
                static_cast<PegRadioButton *>(sibling)->SetSelected(false);
            }
        }
    }
    selected_ = selected;
    Repaint(*this);
    CheckSendSignal(selected ? PSF_DOT_ON : PSF_DOT_OFF);
}

void PegRadioButton::Draw() {
    BeginDraw();
    SIGNED top = mReal.wTop + (mReal.Height() - 24) / 2;
    Bitmap({mReal.wLeft, top}, &radioImages[(Enabled() ? 0 : 2) + (selected_ ? 1 : 0)]);
    Label(*this, text_, font_, mReal.wLeft + 26, Enabled());
    EndDraw();
}

SIGNED PegRadioButton::Message(const PegMessage &message) {
    if (Enabled() && Activated(*this, message)) {
        SetSelected(true);
    }
    return PegButton::Message(message);
}

PegCheckBox::PegCheckBox(const PegRect &rect, const TCHAR *text, WORD id, bool checked)
    : PegTextButton(rect, text, id, AF_ENABLED | AF_TRANSPARENT), checked_(checked) {
    Type(TYPE_CHECKBOX);
    AddStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
    SetSignals(SIGMASK(PSF_CHECK_ON) | SIGMASK(PSF_CHECK_OFF));
}

bool PegCheckBox::IsChecked() const {
    return checked_;
}

void PegCheckBox::SetChecked(bool checked) {
    if (checked_ != checked) {
        checked_ = checked;
        Repaint(*this);
        CheckSendSignal(checked ? PSF_CHECK_ON : PSF_CHECK_OFF);
    }
}

void PegCheckBox::Draw() {
    BeginDraw();
    SIGNED x = mReal.wLeft + 3;
    SIGNED y = mReal.wTop + (mReal.Height() - 18) / 2;
    PegColor box(0x8410, WHITE, CF_FILL);
    Rectangle({x, y, SIGNED(x + 17), SIGNED(y + 17)}, box);
    if (checked_) {
        PegColor ink(BLACK, 0, CF_NONE);
        Line(x + 3, y + 8, x + 7, y + 13, ink, 2);
        Line(x + 7, y + 13, x + 14, y + 3, ink, 2);
    }
    Label(*this, text_, font_, mReal.wLeft + 26, Enabled());
    EndDraw();
}

SIGNED PegCheckBox::Message(const PegMessage &message) {
    if (Enabled() && Activated(*this, message)) {
        SetChecked(!checked_);
    }
    return PegButton::Message(message);
}

CPDialog::CPDialog(const PegRect &rect, const TCHAR *title) : CPMainFrame(rect, title) {
    RemoveStatus(PSF_SIZEABLE | PSF_MOVEABLE);
    SetColor(PCI_NORMAL, WHITE);
}

SIGNED CPDialog::Message(const PegMessage &message) {
    if (message.wType == PM_CLOSE || (message.wType == PM_KEY && message.iData == 27)) {
        Complete(false);
        return 0;
    }
    if (message.wType == PM_BEGIN_MOVE) {
        return 0;
    }
    return CPMainFrame::Message(message);
}

bool CPDialog::OnCommand(WORD id) {
    if (id == DialogAccept || id == DialogCancel) {
        Complete(id == DialogAccept);
        return true;
    }
    return false;
}

void CPDialog::AddActions(const TCHAR *accept, const TCHAR *cancel) {
    SIGNED y = mClient.wBottom - 40;
    SIGNED l = mClient.wLeft + 5;
    SIGNED r = mClient.wRight - 100;
    Add(new PegTextButton({l, y, SIGNED(l + 97), SIGNED(y + 34)}, accept, DialogAccept), FALSE);
    Add(new PegTextButton({r, y, SIGNED(r + 97), SIGNED(y + 34)}, cancel, DialogCancel), FALSE);
}

namespace {
const TCHAR *const languages[] = {u"Deutsch", u"English", u"Espa\ued12ol", u"Fran\ued08ais", u"Suomi"};
const TCHAR *const keyboards[] = {u"QWERTY", u"AZERTY", u"QWERTZ", u"ABC"};
const TCHAR *const batteries[] = {u"Alkaline batteries", u"Ni-MH batteries"};

class SetupDialog : public CPDialog {
  public:
    SetupDialog(unsigned stage, unsigned selection)
        : CPDialog({10, 0, 308, SIGNED(stage == 0 || stage == 3 ? 358 : 258)}, Title(stage)), stage_(stage),
          selection_(selection) {
        const TCHAR *const *items = keyboards;
        unsigned count = 4;
        SIGNED top = mClient.wTop + 58;
        const TCHAR *prompt = u"Select the keyboard format.";
        if (stage == 0) {
            items = languages;
            count = 5;
            top = mClient.wTop + 80;
            prompt = u"Set the system language.";
        } else if (stage == 2) {
            items = batteries;
            count = 2;
            prompt = u"Select the type of batteries that are loaded.";
            top = mClient.wTop + 100;
            SetCloseButton(false);
        } else if (stage == 3) {
            prompt = selection ? u"You selected Ni-MH batteries."
                               : u"You selected alkaline batteries.";
        }
        if (stage < 3) {
            AddText(prompt, 20, stage == 1 ? 54 : stage == 2 ? 90 : 67);
        } else {
            AddText(u"Warning", 20, 50);
            AddText(prompt, 90, 134);
        }
        if (stage < 3) {
            SIGNED left = mClient.wLeft + (stage == 1 ? 20 : 30);
            SIGNED right = mClient.wRight - 30;
            SIGNED row = stage == 0 ? 34 : 26;
            for (unsigned i = 0; i < count; ++i) {
                SIGNED y = top + i * row;
                Add(new PegRadioButton({left, y, right, SIGNED(y + row - 1)}, items[i],
                                       ChoiceBase + i, i == selection),
                    FALSE);
            }
            if (stage == 2) {
                SIGNED x = (mClient.wLeft + mClient.wRight) / 2 - 48;
                SIGNED y = mClient.wBottom - 40;
                Add(new PegTextButton({x, y, SIGNED(x + 97), SIGNED(y + 34)}, u"Set",
                                      DialogAccept),
                    FALSE);
            } else {
                AddActions();
            }
        } else {
            AddText(u"Battery capacity detection depends on battery type. OK?", 140, 220);
            AddActions(u"OK", u"Cancel");
        }
    }

  protected:
    void Complete(bool accepted) override {
        if (!Parent() || completed_) {
            return;
        }
        completed_ = true;
        if (accepted && stage_ < 3) {
            for (auto *child = First(); child; child = child->Next()) {
                if (child->Type() == TYPE_RADIOBUTTON &&
                    static_cast<PegRadioButton *>(child)->IsSelected()) {
                    selection_ = child->Id() - ChoiceBase;
                    break;
                }
            }
        }
        PegMessage next(Parent(), SetupNext);
        next.iData = accepted ? 1 : 0;
        next.lData = selection_;
        MessageQueue()->Push(next);
    }

  private:
    unsigned stage_, selection_;
    bool completed_ = false;

    void AddText(const TCHAR *text, SIGNED top, SIGNED bottom) {
        auto *box =
            new PegTextBox({SIGNED(mClient.wLeft + 4), SIGNED(mClient.wTop + top),
                            SIGNED(mClient.wRight - 4), SIGNED(mClient.wTop + bottom)},
                           0, FF_NONE | TJ_LEFT | EF_WRAP, const_cast<TCHAR *>(text), 160);
        box->SetFont(&StockFont1);
        box->RemoveStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
        Add(box, FALSE);
    }

    static const TCHAR *Title(unsigned stage) {
        if (stage == 0) {
            return u"Language";
        }
        if (stage == 1) {
            return u"Keyboard";
        }
        return stage == 2 ? u"Battery Settings" : u"Warning";
    }
};

class SetupHost : public PegWindow {
  public:
    explicit SetupHost(const PegRect &rect) : PegWindow(rect, FF_NONE) {
        SetColor(PCI_NORMAL, WHITE);
        RemoveStatus(PSF_SIZEABLE | PSF_MOVEABLE);
        AddStatus(PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        Open();
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType != SetupNext) {
            return PegWindow::Message(message);
        }
        if (dialog_) {
            Remove(dialog_, FALSE);
            delete dialog_;
            dialog_ = nullptr;
        }
        if (message.iData) {
            if (stage_ < 3) {
                selections_[stage_] = message.lData;
            }
            ++stage_;
        } else if (stage_ >= 2) {
            stage_ = 2;
        } else {
            ++stage_;
        }
        if (stage_ == 4) {
            trace(selections_[2] ? "PEG first boot complete Ni-MH\n"
                                 : "PEG first boot complete alkaline\n");
            if (Parent()) {
                Parent()->Remove(this);
            }
        } else {
            Open();
            Repaint(*this);
        }
        return 0;
    }

  private:
    unsigned stage_ = 0;
    unsigned selections_[3] = {1, 0, 0};
    SetupDialog *dialog_ = nullptr;

    void Open() {
        dialog_ = new SetupDialog(stage_, selections_[stage_ < 3 ? stage_ : 2]);
        Add(dialog_, FALSE);
        const char *names[] = {"PEG setup language\n", "PEG setup keyboard\n",
                               "PEG setup battery\n", "PEG setup confirmation\n"};
        trace(names[stage_]);
    }
};
} // namespace

void StartFirstBootSetup(PegPresentationManager *presentation) {
    presentation->Add(new SetupHost(presentation->mClient));
}
