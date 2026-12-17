#include <gui/peg/cpcontrols.hpp>
#include <gui/peg/mcs_stub.hpp>
extern PegFont StockFont3;
extern "C" void trace(const char *);
extern "C" unsigned peg_heap_used();

namespace {
constexpr WORD TabId = 0x4b0, Result = FIRST_USER_MESSAGE + 60;
constexpr WORD Lang = 0x451, Keyboard = 0x452, Battery = 0x457, Memory = 0x450, About = 0x44c;
const TCHAR *const langs[] = {u"Deutsch", u"English", u"Espa\ued12ol", u"Fran\ued08ais",
                              u"Suomi"};
const TCHAR *const keys[] = {u"QWERTY", u"AZERTY", u"QWERTZ", u"ABC"};
const TCHAR *const batteries[] = {u"Alkaline", u"Ni-MH"};
const PegMenuDescription sysMenu[] = {
    {u"About", About, AF_ENABLED, nullptr},
    {u"Touch Panel Alignment", 0x44d, 0, nullptr},
    {u"Ending Screen", 0x454, 0, nullptr},
    {u"Memory Management", Memory, AF_ENABLED, nullptr},
    {u"Shift Keys", 0x456, 0, nullptr},
    {u"Keyboard", Keyboard, AF_ENABLED, nullptr},
    {u"Language", Lang, AF_ENABLED, nullptr},
    {u"Power Properties", 0x44f, 0, nullptr},
    {u"Display Settings", 0x455, 0, nullptr},
    {u"Battery Settings", Battery, AF_ENABLED, nullptr},
    {u"Initialize", 0x453, 0, nullptr},
    {u"Reset", 0x44e, 0, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {{u"System", 0, AF_ENABLED, sysMenu},
                                    {nullptr, 0, 0, nullptr}};

void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

void Number(TCHAR *buf, unsigned value) {
    static constexpr unsigned powers[] = {1000000, 100000, 10000, 1000, 100, 10, 1};
    bool begun = false;
    for (unsigned p : powers) {
        unsigned n = 0;
        while (value >= p && n < 9) {
            value -= p;
            ++n;
        }
        if (n || begun || p == 1) {
            *buf++ = u'0' + n;
            begun = true;
        }
    }
    *buf = 0;
}

class SystemPage : public PegWindow {
  public:
    SystemPage(const PegRect &r, unsigned page) : PegWindow(r, FF_NONE), page_(page) {
        SetColor(PCI_NORMAL, WHITE);
    }

    void Draw() override {
        BeginDraw();
        Rectangle(mReal, PegColor(WHITE, WHITE, CF_FILL), 0);
        const auto r = mReal;
        SIGNED x = r.wLeft + 7, y = r.wTop + 8;
        if (page_ == 0) {
            CPPEG::DrawShadowText(*this, {x, y}, u"Storage", &StockFont3);
            CPPEG::DrawShadowText(*this, {x, SIGNED(y + 35)}, u"Storage volume not mounted",
                                  &StockFont3);
        } else if (page_ == 1) {
            CPPEG::DrawShadowText(*this, {x, y}, u"Main Memory", &StockFont3);
            y += 28;
            unsigned total = 0;
            for (unsigned f = 0; f < MCS::FolderCount(); ++f) {
                unsigned n = MCS::FileCount(f);
                total += n;
                TCHAR number[10];
                Number(number, n);
                CPPEG::DrawShadowText(*this, {x, y}, MCS::FolderName(f), &StockFont3);
                CPPEG::DrawShadowText(*this, {SIGNED(r.wRight - 45), y}, number, &StockFont3);
                Line(x, y + 21, r.wRight - 7, y + 21, PegColor(0xef7d, 0, CF_NONE));
                y += 25;
            }
            y += 10;
            TCHAR num[10];
            Number(num, total);
            CPPEG::DrawShadowText(*this, {x, y}, u"Program files", &StockFont3);
            CPPEG::DrawShadowText(*this, {SIGNED(r.wRight - 45), y}, num, &StockFont3);
            y += 30;
            CPPEG::DrawShadowText(*this, {x, y}, u"PEG heap used (KiB)", &StockFont3);
            Number(num, peg_heap_used() >> 10);
            CPPEG::DrawShadowText(*this, {SIGNED(r.wRight - 45), y}, num, &StockFont3);
            y += 27;
            PegRect bar = {x, y, SIGNED(r.wRight - 8), SIGNED(y + 17)};
            Rectangle(bar, PegColor(0x8410, WHITE, CF_FILL), 1);
            SIGNED used = (unsigned(bar.Width() - 2) * peg_heap_used()) >> 19;
            if (used > bar.Width() - 2) {
                used = bar.Width() - 2;
            }
            if (used) {
                Rectangle({SIGNED(x + 1), SIGNED(y + 1), SIGNED(x + used), SIGNED(y + 16)},
                          PegColor(0x45bc, 0x45bc, CF_FILL), 0);
            }
        } else {
            CPPEG::DrawShadowText(*this, {x, y}, u"eActivity", &StockFont3);
            CPPEG::DrawShadowText(*this, {x, SIGNED(y + 35)}, u"eActivity storage not ported",
                                  &StockFont3);
        }
        EndDraw();
    }

  private:
    unsigned page_;
};

class SystemModule : public CPModuleWindow {
  public:
    explicit SystemModule(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
        tabs_ = new PegResizableNotebook({r.wLeft, r.wTop, r.wRight, SIGNED(r.wBottom - 66)},
                                         TabId, 3);
        tabs_->SetTabString(0, u"Storage");
        tabs_->SetTabString(1, u"Main Memory");
        tabs_->SetTabString(2, u"eActivity");
        for (unsigned i = 0; i < 3; ++i) {
            tabs_->SetPageClient(i, new SystemPage(tabs_->PageRectangle(), i));
        }
        Add(tabs_, FALSE);
        Add(new PegTextButton({SIGNED(r.wLeft + 10), SIGNED(r.wBottom - 60),
                               SIGNED(r.wLeft + 107), SIGNED(r.wBottom - 26)},
                              u"Delete", 100, 0),
            FALSE);
        note_ = new PegPrompt({SIGNED(r.wLeft + 4), SIGNED(r.wBottom - 24),
                               SIGNED(r.wRight - 4), SIGNED(r.wBottom - 4)},
                              u"Storage unavailable");
        Add(note_, FALSE);
    }

    void MemoryPage() {
        tabs_->SelectTab(1);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == SIGNAL(TabId, PSF_CLICKED)) {
            note_->SetText(tabs_->SelectedTab() == 0   ? u"Storage unavailable"
                           : tabs_->SelectedTab() == 1 ? u"Session-only MCS"
                                                       : u"eActivity unavailable");
            Repaint(*this);
            return 0;
        }
        if (m.wType == PM_KEY &&
            (m.iData == 0x92 || m.iData == 0x93 || m.iData == 608 || m.iData == 609)) {
            return tabs_->Message(m);
        }
        return CPModuleWindow::Message(m);
    }

  private:
    PegResizableNotebook *tabs_;
    PegPrompt *note_;
};

class SettingDialog : public CPDialog {
  public:
    SettingDialog(unsigned item, bool confirm = false, unsigned selected = 0)
        : CPDialog({10, 0, 308, SIGNED(item == 0 || confirm ? 358 : 258)},
                   confirm     ? u"Warning"
                   : item == 0 ? u"Language"
                   : item == 1 ? u"Keyboard"
                   : item == 2 ? u"Battery Settings"
                               : u"About"),
          item_(item), confirm_(confirm), selected_(selected) {
        if (item == 3) {
            Add(new PegPrompt({20, 57, 295, 85}, u"CPPEG / PVOS 7002"), FALSE);
            Add(new PegPrompt({20, 94, 295, 122}, u"Native SH4 diagnostic port"), FALSE);
            AddActions(u"OK", u"Cancel");
        } else if (confirm) {
            Add(new PegPrompt({22, 55, 290, 80}, selected
                                                     ? u"You selected Ni-MH batteries."
                                                     : u"You selected alkaline batteries."),
                FALSE);
            auto *box =
                new PegTextBox({22, 115, 296, 225}, 0, FF_NONE | TJ_LEFT | EF_WRAP,
                               u"Battery capacity detection depends on battery type. OK?", 100);
            box->SetFont(&StockFont3);
            box->SetColor(PCI_NTEXT, 0x5acb);
            box->SetTextShadow(TRUE);
            Add(box, FALSE);
            AddActions(u"OK", u"Cancel");
        } else {
            Add(new PegPrompt({20, 52, 296, 82}, item == 0 ? u"Set the system language."
                                                 : item == 1
                                                     ? u"Select the keyboard format."
                                                     : u"Select the type of batteries."),
                FALSE);
            choices_ = new PegVertList({40, 90, 278, SIGNED(mClient.wBottom - 50)});
            choices_->AddChoices(item == 0   ? langs
                                 : item == 1 ? keys
                                             : batteries,
                                 item == 0   ? 5
                                 : item == 1 ? 4
                                             : 2,
                                 CPPEG::SetupSelection(item), 120);
            Add(choices_, FALSE);
            AddActions();
        }
    }

    unsigned Item() const {
        return item_;
    }

    bool Confirm() const {
        return confirm_;
    }

    unsigned Selection() const {
        return choices_ ? choices_->SelectedId() - 120 : selected_;
    }

  protected:
    void Complete(bool accepted) override {
        if (!Parent() || finished_) {
            return;
        }
        finished_ = true;
        PegMessage m(Parent(), Result);
        m.iData = accepted;
        MessageQueue()->Push(m);
    }

  private:
    unsigned item_;
    bool confirm_;
    unsigned selected_;
    bool finished_ = false;
    PegVertList *choices_ = nullptr;
};

class SystemFrame : public CPMainFrame {
  public:
    explicit SystemFrame(const PegRect &r) : CPMainFrame(r, nullptr, menus, u"English") {
        SetColor(PCI_NORMAL, WHITE);
        auto *bar = new PegToolBar({0, 28, 319, 63});
        using CPPEG::ToolIcon;
        bar->AddButton(0x44e, ToolIcon::SysReset, false);
        bar->AddButton(0x453, ToolIcon::SysInit, false);
        bar->AddButton(0x455, ToolIcon::SysDisplay, false);
        bar->AddButton(0x44f, ToolIcon::SysPower, false);
        bar->AddButton(Lang, ToolIcon::SysLang);
        bar->AddButton(Keyboard, ToolIcon::SysKeyboard);
        bar->AddButton(0x456, ToolIcon::SysShift, false);
        bar->AddButton(Memory, ToolIcon::SysMemory);
        bar->AddButton(0x454, ToolIcon::SysEnding, false);
        bar->AddButton(0x44d, ToolIcon::SysTouch, false);
        bar->AddButton(Battery, ToolIcon::SysBattery);
        bar->AddButton(About, ToolIcon::SysAbout);
        AttachToolBar(bar);
        module_ = new SystemModule(mClient);
        AttachModule(module_);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_SHOW) {
            SetStatusText(langs[CPPEG::SetupSelection(0)]);
        }
        if (m.wType == Result && dialog_) {
            unsigned item = dialog_->Item(), value = dialog_->Selection();
            bool confirm = dialog_->Confirm();
            Remove(dialog_, FALSE);
            delete dialog_;
            dialog_ = nullptr;
            if (m.iData && item == 2 && !confirm) {
                ShowDialog(2, true, value);
            } else if (m.iData && item < 3) {
                CPPEG::SetSetupSelection(item, value);
                SetStatusText(langs[CPPEG::SetupSelection(0)]);
                trace("PEG settings selection saved\n");
            }
            Repaint(*this);
            return 0;
        }
        if (m.wType == PM_CLOSE) {
            if (dialog_) {
                Remove(dialog_, FALSE);
                delete dialog_;
                dialog_ = nullptr;
            }
            trace("PEG settings closed\n");
        }
        return CPMainFrame::Message(m);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (dialog_) {
            return true;
        }
        if (id == Lang || id == Keyboard || id == Battery || id == About) {
            ShowDialog(id == Lang ? 0 : id == Keyboard ? 1 : id == Battery ? 2 : 3);
            return true;
        }
        if (id == Memory) {
            module_->MemoryPage();
            return true;
        }
        return false;
    }

  private:
    SystemModule *module_;
    SettingDialog *dialog_ = nullptr;

    void ShowDialog(unsigned item, bool confirm = false, unsigned value = 0) {
        dialog_ = new SettingDialog(item, confirm, value);
        dialog_->AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        Add(dialog_, FALSE);
        Repaint(*this);
        trace("PEG settings dialog opened\n");
    }
};

SystemFrame *systemFrame = nullptr;
} // namespace

void OpenSettings(PegPresentationManager *presentation) {
    if (!systemFrame) {
        systemFrame = new SystemFrame(presentation->mClient);
    }
    if (!systemFrame->Parent()) {
        presentation->Add(systemFrame);
    }
    trace("PEG settings opened\n");
}
