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
    Sort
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
bool HandleAuxHardwareKey(unsigned key, unsigned direction);

class CPSplitFrame : public CPMainFrame {
  public:
    static constexpr WORD ResizeCommand = 0x37a, SwapCommand = 0x37b;
    CPSplitFrame(const PegRect &rect, const PegMenuDescription *menu, const TCHAR *status);
    void AttachPanes(CPModuleWindow *top, CPModuleWindow *bottom);
    void SelectPane(CPModuleWindow *pane);
    void ToggleSecondWindow();
    void SwapWindows();

    bool Split() const {
        return split_;
    }

    SIGNED Message(const PegMessage &message) override;

  protected:
    bool OnCommand(WORD id) override;
    void LayoutPanes();

  private:
    CPModuleWindow *top_ = nullptr, *bottom_ = nullptr, *active_ = nullptr;
    bool split_ = true;
};

class CPScrollBar : public PegThing {
  public:
    CPScrollBar(const PegRect &rect, WORD id, unsigned total, unsigned page, bool horizontal = false);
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
