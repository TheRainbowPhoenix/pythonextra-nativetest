#include <gui/peg/cpcontrols.hpp>
extern "C" {
#include "../../../firmware/serial.h"
void trace(const char *);
}

namespace {
constexpr WORD CmdClose = 0x3e9, CmdSetup = 0xc8c, CmdTransmit = 0xce4, CmdReceive = 0xd48,
               CmdCommon = 0x770;
constexpr WORD Set = 0x3ff, Cancel = 0x3eb, Default = 0x40a;
constexpr WORD DialogResult = FIRST_USER_MESSAGE + 41;
constexpr WORD TransferTimer = 4;
const TCHAR *const cables[] = {u"3pin cable", u"USB cable"};
const TCHAR *const speeds[] = {u"9600 bps", u"38400 bps", u"115200 bps"};
const TCHAR *const wakeup[] = {u"On", u"Off"};
const unsigned char rates[] = {5, 7, 9};
const unsigned char packet[] = "ClassPad SCIF test\r\n";

struct Settings {
    unsigned cable = 1, speed = 2, wake = 0;
};

const PegMenuDescription systemMenu[] = {
    {u"Close", CmdClose, AF_ENABLED, nullptr},
    {u"", 0, BF_SEPARATOR, nullptr},
    {u"Keyboard", 0x771, 0, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription examMenu[] = {
    {u"Help", 0x900, 0, nullptr},
    {u"Unlock Exam Mode", 0x901, 0, nullptr},
    {u"Enter Exam Mode", 0x902, 0, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription setupMenu[] = {
    {u"Open Setup Menu", CmdSetup, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription linkMenu[] = {
    {u"OS Update", 0xfa7, 0, nullptr},
    {u"", 0, BF_SEPARATOR, nullptr},
    {u"Receive", CmdReceive, AF_ENABLED, nullptr},
    {u"Transmit", CmdTransmit, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {
    {u"\ueea0", 0, AF_ENABLED, systemMenu},
    {u"Exam", 0, AF_ENABLED, examMenu},
    {u"Setup", 0, AF_ENABLED, setupMenu},
    {u"Link", 0, AF_ENABLED, linkMenu},
    {nullptr, 0, 0, nullptr},
};

class CommunicationSetup : public CPDialog {
  public:
    explicit CommunicationSetup(Settings value)
        : CPDialog({10, 0, 308, 358}, u"Communication") {
        const TCHAR *labels[] = {u"Cable Type", u"Speed (3Pin)", u"Wakeup Enable"};
        const TCHAR *const *lists[] = {cables, speeds, wakeup};
        unsigned counts[] = {2, 3, 2};
        unsigned selected[] = {value.cable, value.speed, value.wake};
        for (unsigned i = 0; i < 3; ++i) {
            SIGNED x = mClient.wLeft + 10;
            SIGNED y = mClient.wTop + 4 + i * 50;
            SIGNED right = mClient.wRight - 10;
            Add(new PegPrompt({x, y, right, SIGNED(y + 17)}, labels[i]), FALSE);
            fields_[i] = new PegComboBox({x, SIGNED(y + 19), right, SIGNED(y + 44)}, 0x43c + i,
                                         lists[i], counts[i], selected[i]);
            Add(fields_[i], FALSE);
        }
        SIGNED y = mClient.wBottom - 40;
        SIGNED left[] = {SIGNED(mClient.wLeft + 5),
                         SIGNED(mClient.wLeft + mClient.Width() / 2 - 48),
                         SIGNED(mClient.wRight - 100)};
        const TCHAR *buttons[] = {u"Set", u"Cancel", u"Default"};
        const WORD ids[] = {Set, Cancel, Default};
        for (unsigned i = 0; i < 3; ++i) {
            Add(new PegTextButton({left[i], y, SIGNED(left[i] + 97), SIGNED(y + 34)},
                                  buttons[i], ids[i]),
                FALSE);
        }
        Sync();
    }

    Settings Value() const {
        return {fields_[0]->SelectedIndex(), fields_[1]->SelectedIndex(),
                fields_[2]->SelectedIndex()};
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == Set || id == Cancel) {
            Complete(id == Set);
            return true;
        }
        if (id == Default) {
            fields_[0]->Select(1);
            fields_[1]->Select(2);
            fields_[2]->Select(0);
            Sync();
            return true;
        }
        if (id >= 0x43c && id <= 0x43e) {
            Sync();
            return true;
        }
        return CPDialog::OnCommand(id);
    }

    void Complete(bool accepted) override {
        PegMessage result(Parent(), DialogResult);
        result.iData = accepted;
        MessageQueue()->Push(result);
    }

  private:
    PegComboBox *fields_[3]{};

    void Sync() {
        if (fields_[0]->SelectedIndex() == 0) {
            fields_[1]->Enable();
        } else {
            fields_[1]->Disable();
        }
    }
};

class CommunicationModule : public CPModuleWindow {
  public:
    explicit CommunicationModule(const PegRect &rect) : CPModuleWindow(rect) {
        SetColor(PCI_NORMAL, WHITE);
        for (unsigned i = 0; i < 5; ++i) {
            SIGNED x = i == 0 ? 4 : 20;
            SIGNED y = 74 + i * 20;
            lines_[i] = new PegPrompt({x, y, 310, SIGNED(y + 18)}, u"");
            Add(lines_[i], FALSE);
        }
    }

    void Update(Settings s, const TCHAR *state) {
        lines_[0]->SetText(u"Current Setting:");
        lines_[1]->SetText(cables[s.cable]);
        lines_[2]->SetText(s.cable == 0 ? speeds[s.speed] : u"");
        lines_[3]->SetText(s.wake == 0 ? u"Wakeup Enabled" : u"Wakeup Disabled");
        lines_[4]->SetText(state);
        if (StatusIs(PSF_VISIBLE)) {
            Invalidate(mReal);
            Draw();
        }
    }

  private:
    PegPrompt *lines_[5]{};
};

class TransferDialog : public CPDialog {
  public:
    TransferDialog(bool send, bool serial)
        : CPDialog({10, 0, 308, 258}, send ? u"Transmit" : u"Receive") {
        Add(new PegPrompt({22, 50, 296, 72}, serial ? u"SCIF diagnostic" : u"USB cable"),
            FALSE);
        Add(new PegPrompt({22, 80, 296, 102},
                          serial ? (send ? u"Send fixed test packet?" : u"Wait for raw data?")
                                 : u"USB transport not yet ported"),
            FALSE);
        Add(new PegPrompt({22, 110, 296, 132},
                          serial ? u"Not a ClassPad file transfer" : u"No data will be sent"),
            FALSE);
        AddActions(serial ? u"Start" : u"OK");
    }

  protected:
    void Complete(bool accepted) override {
        PegMessage result(Parent(), DialogResult);
        result.iData = accepted;
        MessageQueue()->Push(result);
    }
};

class CommunicationFrame : public CPMainFrame {
  public:
    explicit CommunicationFrame(const PegRect &rect)
        : CPMainFrame(rect, nullptr, menus, u"Data Communication") {
        SetColor(PCI_NORMAL, WHITE);
        auto *bar = new PegToolBar({0, 28, 319, 64});
        bar->AddButton(CmdTransmit, CPPEG::ToolIcon::Transmit);
        bar->AddButton(CmdReceive, CPPEG::ToolIcon::Receive);
        bar->AddButton(CmdCommon, CPPEG::ToolIcon::Common, false);
        AttachToolBar(bar);
        module_ = new CommunicationModule(mClient);
        AttachModule(module_);
        module_->Update(settings_, u"");
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == DialogResult && dialog_) {
            bool accepted = message.iData != 0;
            WORD action = action_;
            if (accepted && action == CmdSetup) {
                settings_ = static_cast<CommunicationSetup *>(dialog_)->Value();
            }
            Remove(dialog_, FALSE);
            delete dialog_;
            dialog_ = nullptr;
            Invalidate(mReal);
            Draw();
            if (accepted && action == CmdSetup) {
                module_->Update(settings_, u"");
                trace("PEG communication settings applied\n");
            } else if (accepted && settings_.cable == 0) {
                StartTransfer(action == CmdTransmit);
            }
            return 0;
        }
        if (message.wType == PM_TIMER && message.iData == TransferTimer) {
            PollTransfer();
            return 0;
        }
        if (message.wType == PM_CLOSE) {
            StopTransfer();
        }
        return CPMainFrame::Message(message);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (dialog_) {
            return true;
        }
        if (id == CmdClose) {
            StopTransfer();
            trace("PEG communication closed\n");
            PegMessage close(this, PM_CLOSE);
            MessageQueue()->Push(close);
            return true;
        }
        if (id == CmdSetup || id == CmdTransmit || id == CmdReceive) {
            StopTransfer();
            action_ = id;
            if (id == CmdSetup) {
                dialog_ = new CommunicationSetup(settings_);
                trace("PEG communication setup\n");
            } else {
                dialog_ = new TransferDialog(id == CmdTransmit, settings_.cable == 0);
                trace(id == CmdTransmit ? "PEG communication transmit\n"
                                        : "PEG communication receive\n");
            }
            dialog_->AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
            Add(dialog_, FALSE);
            Invalidate(mReal);
            Draw();
            return true;
        }
        return false;
    }

  private:
    CommunicationModule *module_ = nullptr;
    CPDialog *dialog_ = nullptr;
    Settings settings_{};
    WORD action_ = 0;
    bool active_ = false, sending_ = false;
    unsigned ticks_ = 0;

    void StartTransfer(bool send) {
        unsigned char mode[6] = {0, rates[settings_.speed], 0, 0, 0, 0};
        trace(send ? "PEG SCIF TX start\n" : "PEG SCIF RX start\n");
        if (os_serial_open(mode)) {
            module_->Update(settings_, u"SCIF open failed");
            trace("PEG SCIF open failed\n");
            return;
        }
        active_ = true;
        sending_ = send;
        ticks_ = 0;
        if (send && os_serial_write(packet, sizeof(packet) - 1)) {
            StopTransfer();
            module_->Update(settings_, u"SCIF write failed");
            return;
        }
        module_->Update(settings_, send ? u"Transmitting..." : u"Standby...");
        SetTimer(TransferTimer, 1, 1);
    }

    void PollTransfer() {
        if (!active_) {
            return;
        }
        if (sending_ && os_serial_txidle()) {
            StopTransfer();
            module_->Update(settings_, u"SCIF transmit complete");
            trace("PEG SCIF TX complete\n");
        } else if (!sending_ && os_serial_pollrx()) {
            unsigned char data[64];
            uint16_t count = 0;
            os_serial_read(data, sizeof(data), &count);
            StopTransfer();
            module_->Update(settings_, u"SCIF data received");
            trace("PEG SCIF RX complete\n");
            if (count) {
                static const char hex[] = "0123456789abcdef";
                char report[3] = {0, 0, 0};
                for (unsigned i = 0; i < count; ++i) {
                    report[0] = hex[data[i] >> 4];
                    report[1] = hex[data[i] & 15];
                    trace(report);
                }
                trace("\n");
            }
        } else if (++ticks_ >= 120) {
            StopTransfer();
            module_->Update(settings_, u"SCIF timeout");
            trace("PEG SCIF timeout\n");
        }
    }

    void StopTransfer() {
        if (active_) {
            KillTimer(TransferTimer);
            os_serial_close(1);
            active_ = false;
        }
    }
};
} // namespace

void OpenCommunication(PegPresentationManager *presentation) {
    static CommunicationFrame *frame = nullptr;
    if (!frame) {
        frame = new CommunicationFrame(presentation->mClient);
    }
    if (!frame->Parent()) {
        presentation->Add(frame);
    }
    trace("PEG communication open\n");
}
