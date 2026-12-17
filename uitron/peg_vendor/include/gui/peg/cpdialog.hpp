#pragma once
#include <gui/peg/cppeg.hpp>

class PegPrompt : public PegThing {
  public:
    PegPrompt(const PegRect &rect, const TCHAR *text, WORD id = 0);
    void Draw() override;
    void SetText(const TCHAR *text);

  private:
    const TCHAR *text_;
};

class PegRadioButton : public PegTextButton {
  public:
    PegRadioButton(const PegRect &rect, const TCHAR *text, WORD id, bool selected = false);
    bool IsSelected() const;
    void SetSelected(bool selected);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    bool selected_;
};

class PegCheckBox : public PegTextButton {
  public:
    PegCheckBox(const PegRect &rect, const TCHAR *text, WORD id, bool checked = false);
    bool IsChecked() const;
    void SetChecked(bool checked);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    bool checked_;
};

// Boxed vertical radio list used by the firmware setup dialogs.
class PegVertList : public PegWindow {
  public:
    explicit PegVertList(const PegRect &rect);
    void AddChoices(const TCHAR *const *items, unsigned count, unsigned selected, WORD firstId);
    WORD SelectedId();
    void DrawFrame(BOOL fill = TRUE) override;
};

// Completion is queued to the owner, so the dialog is not deleted in a callback.
class CPDialog : public CPMainFrame {
  public:
    CPDialog(const PegRect &rect, const TCHAR *title);
    void DrawFrame(BOOL fill = TRUE) override;
    SIGNED Message(const PegMessage &message) override;

  protected:
    virtual void Complete(bool accepted) = 0;
    bool OnCommand(WORD id) override;
    void AddActions(const TCHAR *accept = u"Set", const TCHAR *cancel = u"Cancel");
};

void StartFirstBootSetup(PegPresentationManager *presentation);

namespace CPPEG {
unsigned SetupSelection(unsigned item);
void SetSetupSelection(unsigned item, unsigned value);
} // namespace CPPEG
