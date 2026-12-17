#include <gui/peg/cpdialog.hpp>

extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
constexpr WORD DialogAccept = 1002;
constexpr WORD DialogCancel = 1003;
constexpr WORD SetupNext = FIRST_USER_MESSAGE + 1;
constexpr WORD ChoiceBase = 120;
unsigned systemSelections[3] = {1, 0, 0};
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
    SIGNED top =
        (thing.mReal.wTop + thing.mReal.wBottom) / 2 - thing.TextHeight(text, font) / 2;
    CPPEG::DrawShadowText(thing, {left, top}, text, font, enabled ? 0x5acb : 0xe71c, enabled);
}
} // namespace

PegPrompt::PegPrompt(const PegRect &rect, const TCHAR *text, WORD id)
    : PegThing(rect, id, FF_NONE), text_(text) {
    Type(TYPE_PROMPT);
    RemoveStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}

void PegPrompt::Draw() {
    BeginDraw();
    Label(*this, text_, &StockFont3, mReal.wLeft, true);
    EndDraw();
}

void PegPrompt::SetText(const TCHAR *text) {
    text_ = text;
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
    SIGNED top = (mReal.wTop + mReal.wBottom) / 2 - 12;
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

PegVertList::PegVertList(const PegRect &rect) : PegWindow(rect, FF_THIN) {
    Type(TYPE_VLIST);
    SetColor(PCI_NORMAL, WHITE);
    AddStatus(PSF_KEEPS_CHILD_FOCUS);
    RemoveStatus(PSF_MOVEABLE | PSF_SIZEABLE);
}

void PegVertList::DrawFrame(BOOL fill) {
    Rectangle(mReal, PegColor(0x8410, WHITE, fill ? CF_FILL : CF_NONE), 1);
}

void PegVertList::AddChoices(const TCHAR *const *items, unsigned count, unsigned selected,
                             WORD firstId) {
    if (!count) {
        return;
    }
    // Avoid a variable division libgcc helper on the freestanding SH target.
    SIGNED height = 0;
    while (height < 30 && unsigned(height + 1) * count <= unsigned(mClient.Height())) {
        ++height;
    }
    for (unsigned i = 0; i < count; ++i) {
        SIGNED y = mClient.wTop + i * height;
        AddToEnd(new PegRadioButton({SIGNED(mClient.wLeft + 2), y, SIGNED(mClient.wRight - 2),
                                     SIGNED(y + height - 2)},
                                    items[i], firstId + i, selected == i),
                 FALSE);
    }
}

WORD PegVertList::SelectedId() {
    for (auto *child = First(); child; child = child->Next()) {
        if (child->Type() == TYPE_RADIOBUTTON &&
            static_cast<PegRadioButton *>(child)->IsSelected()) {
            return child->Id();
        }
    }
    return 0;
}

CPDialog::CPDialog(const PegRect &rect, const TCHAR *title)
    : CPMainFrame(rect, title, nullptr, nullptr, true) {
    RemoveStatus(PSF_SIZEABLE | PSF_MOVEABLE);
    SetColor(PCI_NORMAL, WHITE);
}

void CPDialog::DrawFrame(BOOL fill) {
    if (fill) {
        CPPEG::DrawDialogPattern(*this, mReal, CPPEG::TitleHeight);
    }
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
const TCHAR *const languages[] = {u"Deutsch", u"English", u"Espa\ued12ol", u"Fran\ued08ais",
                                  u"Suomi"};
const TCHAR *const keyboards[] = {u"QWERTY", u"AZERTY", u"QWERTZ", u"ABC"};
const TCHAR *const batteries[] = {u"Alkaline batteries", u"Ni-MH batteries"};

class SetupDialog : public CPDialog {
  public:
    SetupDialog(unsigned stage, unsigned selection)
        : CPDialog({10, 0, 308, SIGNED(stage == 0 || stage == 3 ? 358 : 258)}, Title(stage)),
          stage_(stage), selection_(selection) {
        if (stage == 3) {
            const TCHAR *prompt = selection ? u"You selected Ni-MH batteries."
                                            : u"You selected alkaline batteries.";
            auto *heading =
                new PegPrompt({SIGNED(mClient.wLeft + 95), SIGNED(mClient.wTop + 20),
                               SIGNED(mClient.wRight - 4), SIGNED(mClient.wTop + 50)},
                              u"Warning");
            Add(heading, FALSE);
            AddText(prompt, 90, 134);
            AddText(u"Battery capacity detection depends on battery type. OK?", 140, 220);
            AddActions(u"OK", u"Cancel");
            return;
        }

        const TCHAR *const *items = keyboards;
        unsigned count = 4;
        SIGNED top = 58, bottom = 50, left = 20;
        const TCHAR *prompt = u"Select the keyboard format.";
        if (stage == 0) {
            items = languages;
            count = 5;
            top = 80;
            left = 30;
            prompt = u"Set the system language.";
        } else if (stage == 2) {
            items = batteries;
            count = 2;
            top = 100;
            bottom = 60;
            left = 30;
            prompt = u"Select the type of batteries that are loaded.";
        }
        AddText(prompt, 20, stage == 2 ? 90 : 70);
        choices_ =
            new PegVertList({SIGNED(mClient.wLeft + left), SIGNED(mClient.wTop + top),
                             SIGNED(mClient.wRight - 30), SIGNED(mClient.wBottom - bottom)});
        choices_->AddChoices(items, count, selection, ChoiceBase);
        Add(choices_, FALSE);
        if (stage == 2) {
            SIGNED x = (mClient.wLeft + mClient.wRight) / 2 - 48;
            SIGNED y = mClient.wBottom - 40;
            Add(new PegTextButton({x, y, SIGNED(x + 97), SIGNED(y + 34)}, u"Set", DialogAccept),
                FALSE);
        } else {
            AddActions();
        }
    }

    void Draw() override {
        BeginDraw();
        CPDialog::Draw();
        if (stage_ == 3) {
            Bitmap({SIGNED(mClient.wLeft + 12), SIGNED(mClient.wTop + 5)},
                   CPPEG::WarningBitmap());
        }
        EndDraw();
    }

  protected:
    void Complete(bool accepted) override {
        if (!Parent() || completed_) {
            return;
        }
        completed_ = true;
        if (accepted && choices_) {
            WORD id = choices_->SelectedId();
            if (id >= ChoiceBase) {
                selection_ = id - ChoiceBase;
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
    PegVertList *choices_ = nullptr;

    void AddText(const TCHAR *text, SIGNED top, SIGNED bottom) {
        auto *box =
            new PegTextBox({SIGNED(mClient.wLeft + 4), SIGNED(mClient.wTop + top),
                            SIGNED(mClient.wRight - 4), SIGNED(mClient.wTop + bottom)},
                           0, FF_NONE | TJ_LEFT | EF_WRAP, const_cast<TCHAR *>(text), 160);
        box->SetFont(&StockFont3);
        box->SetColor(PCI_NTEXT, 0x5acb);
        box->SetTextShadow(TRUE);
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
            for (unsigned i = 0; i < 3; ++i) {
                systemSelections[i] = selections_[i];
            }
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

unsigned CPPEG::SetupSelection(unsigned item) {
    return item < 3 ? systemSelections[item] : 0;
}

void CPPEG::SetSetupSelection(unsigned item, unsigned value) {
    static constexpr unsigned limits[] = {5, 4, 2};
    if (item < 3 && value < limits[item]) {
        systemSelections[item] = value;
    }
}
