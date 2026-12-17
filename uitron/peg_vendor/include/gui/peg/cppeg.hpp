#ifndef CPPEG_HPP
#define CPPEG_HPP

#include <gui/peg/peg.hpp>

// Source-level compatibility with the CPPEG widgets, not the Hitachi C++ ABI.
namespace CPPEG {
constexpr SIGNED TitleHeight = 31;
constexpr SIGNED MenuHeight = 20;
constexpr SIGNED StatusHeight = 24;
// Stock action-bar signals, translated to collision-free PEG 1.0 messages.
constexpr WORD SystemOption = 0x318, SystemZoom = 0x328, SystemSwap = 0x338;
constexpr WORD SystemClose = 0x3f8, SystemKeyboard = 0x368, SystemSettings = 0xf20;
constexpr WORD SystemCut = 0xf40, SystemCopy = 0xf41, SystemPaste = 0xf42,
               SystemSelectAll = 0xf43;
void SetClipboardText(const TCHAR *text, unsigned length);
const TCHAR *GetClipboardText();
unsigned ClipboardLength();
void DrawTitlePattern(PegThing &thing, const PegRect &rect);
void DrawButtonPattern(PegThing &thing, const PegRect &rect, bool pressed);
void DrawDialogPattern(PegThing &thing, const PegRect &rect, SIGNED titleHeight);
PegBitmap *WarningBitmap();
void DrawShadowText(PegThing &thing, PegPoint point, const TCHAR *text, PegFont *font,
                    COLORVAL foreground = 0x5acb, bool shadow = true,
                    COLORVAL shadowColor = 0xe71c);
void DrawMenuPattern(PegThing &thing, const PegRect &rect);
void DrawSelectionPattern(PegThing &thing, const PegRect &rect);
void DrawStatusPattern(PegThing &thing, const PegRect &rect);
} // namespace CPPEG

class PegButton : public PegThing {
  public:
    PegButton(const PegRect &rect, WORD id = 0, WORD style = AF_ENABLED);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;
    void Enable();
    void Disable();
    void Style(WORD style) override;

    WORD Style() override {
        return PegThing::Style();
    }

  protected:
    bool Enabled() const;
    bool Pressed() const;
    void DrawFace();
    void SetPressed(bool pressed);
};

class PegTextButton : public PegButton {
  public:
    PegTextButton(const PegRect &rect, const TCHAR *text, WORD id = 0, WORD style = AF_ENABLED);
    void Draw() override;
    void SetFont(PegFont *font);

  protected:
    const TCHAR *text_;
    PegFont *font_;
    void DrawLabel(bool leftAligned);
};

// Descriptions and strings must outlive the menu. A null text ends the array.
struct PegMenuDescription {
    const TCHAR *pText;
    WORD wId;
    WORD wStyle;
    const PegMenuDescription *pSubMenu;
};

class PegMenuButton : public PegTextButton {
  public:
    PegMenuButton(const PegRect &rect, const PegMenuDescription &desc, WORD id, bool inBar);
    void Draw() override;

    const PegMenuDescription *SubMenu() const {
        return submenu_;
    }

  private:
    bool inBar_;
    const PegMenuDescription *submenu_;
};

class PegMenu : public PegThing {
  public:
    PegMenu(const PegRect &rect, const PegMenuDescription *desc, PegThing *owner,
            bool native = false);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    PegThing *owner_;
};

class PegMenuBar : public PegThing {
  public:
    PegMenuBar(const PegRect &rect, const PegMenuDescription *desc, bool application = false);
    void Draw() override;
    void Resize(PegRect rect) override;
    SIGNED Message(const PegMessage &message) override;
    void CloseMenu(bool redraw = true);
    void OpenSystemMenu();

  private:
    const PegMenuDescription *desc_;
    PegMenu *popup_ = nullptr, *submenu_ = nullptr;
    bool application_ = false, generatedCog_ = false;
    void LayoutButtons();
    void OpenMenu(const PegMenuDescription *desc, SIGNED left);
    void OpenSubMenu(const PegMenuDescription *desc, const PegRect &anchor);
    void DestroyMenu(PegMenu *&menu);
    void ForwardCommand(WORD id);
};

class PegTitle : public PegThing {
  public:
    PegTitle(const PegRect &rect, const TCHAR *text);
    void SetCloseButton(bool enabled);
    void Draw() override;
    SIGNED Message(const PegMessage &message) override;

  private:
    const TCHAR *text_;
    bool closeEnabled_ = true;
    bool closePressed_ = false;
};

class PegStatusBar : public PegThing {
  public:
    PegStatusBar(const PegRect &rect, const TCHAR *text);
    void SetText(const TCHAR *text);
    void Draw() override;

  private:
    const TCHAR *text_;
};

class CPMainFrame;

class CPWindow : public PegWindow {
  public:
    explicit CPWindow(const PegRect &rect, WORD style = FF_NONE);
    CPMainFrame *GetMainFrame();
    SIGNED Message(const PegMessage &message) override;

  protected:
    virtual void OnLButtonDown(const PegPoint &) {
    }

    virtual void OnLButtonUp(const PegPoint &) {
    }

    virtual void OnPointerMove(const PegPoint &) {
    }
};

class CPModuleWindow : public CPWindow {
  public:
    explicit CPModuleWindow(const PegRect &rect);
    void DrawFrame(BOOL fill = TRUE) override;
    SIGNED Message(const PegMessage &message) override;

  protected:
    virtual void OnGetFocus() {
    }

    virtual void OnLoseFocus() {
    }
};

class CPMainFrame : public PegDecoratedWindow {
  public:
    static constexpr UCHAR TypeId = 200;
    CPMainFrame(const PegRect &rect, const TCHAR *title,
                const PegMenuDescription *menu = nullptr, const TCHAR *status = nullptr,
                bool dialogChrome = false);
    void InitClient() override;
    void Resize(PegRect rect) override;
    SIGNED Message(const PegMessage &message) override;
    static PegRect FullAppRectangle(const PegRect &screen);
    bool AttachModule(CPModuleWindow *module);
    bool AttachToolBar(PegThing *toolbar);
    // Original frame-level HM_SYS_ZOOM / HM_SYS_SWAP commands.
    static constexpr WORD ResizeCommand = CPPEG::SystemZoom, SwapCommand = CPPEG::SystemSwap;

    bool IsApplication() const {
        return !title_ && menu_ && !dialogChrome_;
    }

    bool HasSecondWindow() const {
        return top_ && bottom_;
    }

    virtual bool ClipboardCommand(WORD command);
    void AttachPanes(CPModuleWindow *top, CPModuleWindow *bottom, bool show = true);
    void AttachSecondWindow(CPModuleWindow *bottom);
    void DetachSecondWindow();
    void SelectPane(CPModuleWindow *pane);
    CPModuleWindow *OtherWindow(CPModuleWindow *pane) const;
    bool ShowSecondWindow();
    bool HideSecondWindow();
    void ToggleSecondWindow();
    void SwapWindows();

    bool Split() const {
        return split_;
    }

    void Draw() override;
    void SetFullScreen(bool enabled);
    bool IsFullScreen() const;
    void SetCloseButton(bool enabled);
    void SetStatusText(const TCHAR *text);
    PegThing *Remove(PegThing *who, BOOL draw = TRUE) override;

  protected:
    virtual bool OnCommand(WORD id);

  private:
    CPModuleWindow *module_ = nullptr;
    PegTitle *title_ = nullptr;
    PegMenuBar *menu_ = nullptr;
    PegStatusBar *status_ = nullptr;
    PegThing *toolbar_ = nullptr;
    bool dialogChrome_ = false;
    bool fullScreen_ = false;
    PegRect restoreRect_;
    void LayoutChrome();
    void LayoutPanes();
    CPModuleWindow *top_ = nullptr, *bottom_ = nullptr, *active_ = nullptr;
    bool split_ = false;
};

#endif
