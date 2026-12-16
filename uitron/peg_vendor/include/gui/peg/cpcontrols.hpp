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
    Paste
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
