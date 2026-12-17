#pragma once
#include <gui/peg/cpdialog.hpp>

namespace CPPEG {
enum class ToolIcon {
    Transmit,
    Receive,
    Common,
    Edit,
    New,
    Open,
    Run,
    Output,
    Main,
    Close,
    Save,
    Cut,
    Copy,
    Paste,
    Resize,
    Swap,
    Decimal,
    Bold,
    Math,
    Justify,
    Cell,
    Plot,
    DelRow,
    DelCol,
    InsRow,
    InsCol,
    Fill,
    Sort,
    SysReset,
    SysInit,
    SysDisplay,
    SysPower,
    SysLang,
    SysKeyboard,
    SysShift,
    SysMemory,
    SysEnding,
    SysTouch,
    SysBattery,
    SysAbout
};
}

class PegBitmapButton : public PegButton {
  public:
    PegBitmapButton(const PegRect &rect, WORD id, CPPEG::ToolIcon icon,
                    WORD style = AF_ENABLED);
    void Draw() override;

  private:
    CPPEG::ToolIcon icon_;
};

class PegToolBar : public PegThing {
  public:
    explicit PegToolBar(const PegRect &rect);
    void AddButton(WORD id, CPPEG::ToolIcon icon, bool enabled = true);
    void Draw() override;
    void Resize(PegRect rect) override;
    SIGNED Message(const PegMessage &message) override;

  private:
    void LayoutButtons();
    unsigned page_ = 0;
    unsigned count_ = 0;
};

class PegComboBox : public PegButton {
  public:
    PegComboBox(const PegRect &rect, WORD id, const TCHAR *const *items, unsigned count,
                unsigned selected);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;
    unsigned SelectedIndex() const;
    void Select(unsigned index);
    void SetItems(const TCHAR *const *items, unsigned count, unsigned selected = 0);

  private:
    const TCHAR *const *items_;
    unsigned count_, selected_;
    PegThing *popup_ = nullptr;
    void OpenList();
    void CloseList();
};

void OpenCommunication(PegPresentationManager *presentation);

void OpenProgramEditor(PegPresentationManager *presentation);
bool HandleEditorHardwareKey(unsigned key, unsigned direction);

void OpenTaskManager(PegPresentationManager *presentation);
void OpenSpreadsheet(PegPresentationManager *presentation);
void OpenKeyboardTest(PegPresentationManager *presentation);
void OpenSettings(PegPresentationManager *presentation);
void OpenEcon(PegPresentationManager *presentation);
bool HandleAuxHardwareKey(unsigned key, unsigned direction);

// Compatibility name for existing clients; the split state belongs to CPMainFrame.
class CPSplitFrame : public CPMainFrame {
  public:
    CPSplitFrame(const PegRect &rect, const PegMenuDescription *menu, const TCHAR *status)
        : CPMainFrame(rect, nullptr, menu, status) {
    }
};

class CPScrollBar : public PegThing {
  public:
    CPScrollBar(const PegRect &rect, WORD id, unsigned total, unsigned page,
                bool horizontal = false);
    void SetRange(unsigned total, unsigned page, unsigned value);

    unsigned Value() const {
        return value_;
    }

    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    unsigned total_, page_, value_ = 0;
    bool horizontal_ = false;
    bool dragging_ = false;
    int arrow_ = 0;
    SIGNED Along(const PegPoint &p) const;
    SIGNED Start() const;
    SIGNED End() const;
    PegRect AxisRect(SIGNED start, SIGNED end) const;
    void DrawArrow(bool end, bool pressed);
    SIGNED offset_ = 0;
    PegRect Thumb() const;
    void Change(unsigned value);
};

class PegResizableNotebook : public PegWindow {
  public:
    static constexpr unsigned MaxTabs = 8;
    PegResizableNotebook(const PegRect &rect, WORD id, unsigned count);
    ~PegResizableNotebook() override;
    void SetTabString(unsigned index, const TCHAR *text);
    void SetPageClient(unsigned index, PegThing *page);
    void SelectTab(unsigned index);

    unsigned SelectedTab() const {
        return selected_;
    }

    PegRect PageRectangle();
    void Resize(PegRect rect) override;
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    const TCHAR *labels_[MaxTabs]{};
    PegThing *pages_[MaxTabs]{};
    unsigned count_, selected_ = 0;
    SIGNED TabHeight();
    PegRect TabRect(unsigned i);
    void DrawTab(unsigned i);
};

namespace CPPEG {
void DrawNotebookTab(PegThing &thing, const PegRect &rect, bool active);
}

void OpenMCSBrowser(PegPresentationManager *presentation);
