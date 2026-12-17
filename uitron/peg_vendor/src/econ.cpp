#include <gui/peg/cpcontrols.hpp>

extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
constexpr WORD PageFirst = 0xb54, SolveFirst = 0xc80;
constexpr WORD Catalog = 0x7ce, Forward = 0x7cd, Options = 0x890, Plot = 0x891;
constexpr WORD OptionsDone = FIRST_USER_MESSAGE + 61;
constexpr unsigned PageCount = 15, NoPage = PageCount;
const TCHAR *const names[PageCount] = {
    u"Simple Interest", u"Compound Interest", u"Cash Flow", u"Amortization",
    u"Interest Conversion", u"Cost/Sell/Margin", u"Day Count", u"Depreciation",
    u"Bond Calculation", u"Break-Even Point", u"Margin of Safety", u"Operating Leverage",
    u"Financial Leverage", u"Combined Leverage", u"Quantity Conversion",
};
const TCHAR *const dayOptions[] = {u"365 days", u"360 days"};
const TCHAR *const simpleFields[] = {u"N", u"I%", u"PV", u"SI", u"SFV"};
const TCHAR *const costFields[] = {u"Cost", u"Sell", u"Margin"};
const TCHAR *const breakFields[] = {u"PRC", u"VCU", u"FC", u"PRF", u"QBE", u"SBE", u"r%"};
const PegMenuDescription calcMenu[] = {
    {u"Calculation Menu", Catalog, AF_ENABLED, nullptr},
    {u"Settings", Options, AF_ENABLED, nullptr},
    {u"Graph", Plot, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription editMenu[] = {
    {u"Cut", CPPEG::SystemCut, AF_ENABLED, nullptr},
    {u"Copy", CPPEG::SystemCopy, AF_ENABLED, nullptr},
    {u"Paste", CPPEG::SystemPaste, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {{u"Edit", 0, AF_ENABLED, editMenu},
                                    {u"Calc", 0, AF_ENABLED, calcMenu},
                                    {nullptr, 0, 0, nullptr}};

bool Supported(unsigned page) {
    return page == 0 || page == 5 || page == 9;
}

void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

// Bounded decimal conversion; the original CPOBCDEdit uses a decimal CAS type.
// This small numeric backend is independent of the UI and rejects malformed input.
bool ReadNumber(const TCHAR *p, double &out) {
    if (!p || !*p) {
        return false;
    }
    bool minus = *p == u'-';
    if (minus || *p == u'+') {
        ++p;
    }
    double v = 0, factor = 1;
    bool decimal = false, digit = false;
    for (; *p; ++p) {
        if (*p == u'.' && !decimal) {
            decimal = true;
        } else if (*p >= u'0' && *p <= u'9') {
            digit = true;
            if (decimal) {
                factor *= 0.1;
                v += (*p - u'0') * factor;
            } else {
                v = v * 10 + (*p - u'0');
            }
            if (v > 100000000.0) {
                return false;
            }
        } else {
            return false;
        }
    }
    out = minus ? -v : v;
    return digit;
}

bool FormatNumber(double value, TCHAR *buffer) {
    if (!(value >= -100000000.0 && value <= 100000000.0)) {
        return false;
    }
    if (value < 0) {
        *buffer++ = u'-';
        value = -value;
    }
    unsigned whole = static_cast<unsigned>(value);
    unsigned fraction = static_cast<unsigned>((value - whole) * 10000 + 0.5);
    if (fraction == 10000) {
        ++whole;
        fraction = 0;
    }
    TCHAR reverse[12];
    unsigned count = 0;
    do {
        reverse[count++] = u'0' + whole % 10;
        whole /= 10;
    } while (whole);
    while (count) {
        *buffer++ = reverse[--count];
    }
    if (fraction) {
        *buffer++ = u'.';
        for (unsigned place = 1000; place; place /= 10) {
            *buffer++ = u'0' + fraction / place;
            fraction %= place;
            if (!fraction) {
                break;
            }
        }
    }
    *buffer = 0;
    return true;
}

class FinanceOptions : public CPDialog {
  public:
    explicit FinanceOptions(unsigned basis)
        : CPDialog({10, 0, 308, 258}, u"Financial Format") {
        Add(new PegPrompt({20, 52, 295, 78}, u"Days in year"), FALSE);
        choices_ = new PegVertList({40, 90, 278, 180});
        choices_->AddChoices(dayOptions, 2, basis, 120);
        Add(choices_, FALSE);
        AddActions(u"Set", u"Cancel");
    }

    unsigned Basis() {
        return choices_->SelectedId() == 121 ? 1 : 0;
    }

  protected:
    void Complete(bool accepted) override {
        if (Parent() && !finished_) {
            finished_ = true;
            PegMessage done(Parent(), OptionsDone);
            done.iData = accepted;
            MessageQueue()->Push(done);
        }
    }

  private:
    PegVertList *choices_;
    bool finished_ = false;
};

// A reusable plot pane, kept separate from field controls. Draws real revenue
// and cost curves, rather than a static graph or an invented ROM bitmap.
class FinancialPlot : public PegThing {
  public:
    explicit FinancialPlot(const PegRect &r) : PegThing(r, 0, FF_NONE) {
        RemoveStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS);
    }

    void Update(double price, double cost, double fixed, double quantity) {
        price_ = price;
        cost_ = cost;
        fixed_ = fixed;
        quantity_ = quantity;
        valid_ = true;
        Repaint(*this);
    }

    void Draw() override {
        BeginDraw();
        Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
        CPPEG::DrawShadowText(*this, {mReal.wLeft + 5, mReal.wTop + 3},
                              u"Revenue / Cost", &StockFont3);
        if (valid_) {
            const SIGNED l = mReal.wLeft + 12, r = mReal.wRight - 10;
            const SIGNED t = mReal.wTop + 27, b = mReal.wBottom - 12;
            const double xmax = quantity_ > 0 ? quantity_ * 1.5 : 1;
            double ymax = price_ * xmax;
            if (fixed_ + cost_ * xmax > ymax) {
                ymax = fixed_ + cost_ * xmax;
            }
            if (ymax <= 0) {
                ymax = 1;
            }
            Line(l, t, l, b, PegColor(0x8410, 0, CF_NONE));
            Line(l, b, r, b, PegColor(0x8410, 0, CF_NONE));
            const SIGNED revenueY = b - SIGNED(price_ * xmax / ymax * (b - t));
            const SIGNED costStart = b - SIGNED(fixed_ / ymax * (b - t));
            const SIGNED costEnd = b - SIGNED((fixed_ + cost_ * xmax) / ymax * (b - t));
            Line(l, b, r, revenueY, PegColor(0x001f, 0, CF_NONE), 2);
            Line(l, costStart, r, costEnd, PegColor(0xf800, 0, CF_NONE), 2);
            const SIGNED x = l + SIGNED(quantity_ / xmax * (r - l));
            const SIGNED y = b - SIGNED(price_ * quantity_ / ymax * (b - t));
            Rectangle({x - 2, y - 2, x + 2, y + 2}, PegColor(0x0000, 0x0000, CF_FILL), 0);
        }
        EndDraw();
    }

  private:
    double price_ = 0, cost_ = 0, fixed_ = 0, quantity_ = 0;
    bool valid_ = false;
};

class FinancialModuleWindow : public CPModuleWindow {
  public:
    explicit FinancialModuleWindow(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
        ShowPage(NoPage);
    }

    void ShowPage(unsigned page) {
        while (First()) {
            PegThing *child = First();
            Remove(child, FALSE);
            MessageQueue()->Purge(child);
            delete child;
        }
        page_ = page;
        plot_ = nullptr;
        status_ = nullptr;
        for (auto &field : fields_) {
            field = nullptr;
        }
        const SIGNED l = mReal.wLeft, r = mReal.wRight, t = mReal.wTop;
        Add(new PegPrompt({l + 10, t + 10, r - 10, t + 31},
                          page == NoPage ? u"Calculation Menu" : names[page]), FALSE);
        if (page == NoPage) {
            // SH FUN_8026b5dc: 20px margins and 20px row advance.
            for (unsigned i = 0; i < PageCount; ++i) {
                SIGNED y = t + 42 + 24 * i;
                Add(new PegTextButton({l + 20, y, r - 20, y + 23}, names[i],
                                      PageFirst + i, Supported(i) ? AF_ENABLED : 0), FALSE);
            }
        } else {
            const TCHAR *const *labels = page == 0 ? simpleFields
                                          : page == 5 ? costFields
                                                      : breakFields;
            count_ = page == 0 ? 5 : page == 5 ? 3 : 7;
            for (unsigned i = 0; i < count_; ++i) {
                SIGNED y = t + 42 + 30 * i;
                bool inputOnly = page == 0 && i < 3;
                bool solve = page != 9 || i == 4 || i == 5;
                if (inputOnly) {
                    Add(new PegPrompt({l + 10, y, l + 92, y + 26}, labels[i]), FALSE);
                } else {
                    Add(new PegTextButton({l + 10, y, l + 92, y + 26}, labels[i],
                                          SolveFirst + i, solve ? AF_ENABLED : 0), FALSE);
                }
                fields_[i] = new PegString({l + 100, y, r - 10, y + 26}, u"", 0xc1c + i,
                                           FF_THIN | AF_ENABLED | EF_EDIT | TT_COPY, 18);
                fields_[i]->SetFont(&StockFont3);
                fields_[i]->SetColor(PCI_NTEXT, 0x5acb);
                fields_[i]->SetColor(PCI_NORMAL, WHITE);
                Add(fields_[i], FALSE);
            }
            if (page == 9) {
                Add(new PegTextButton({l + 10, t + 254, l + 107, t + 282}, u"Graph", Plot),
                    FALSE);
            }
            status_ = new PegPrompt({l + 10, mReal.wBottom - 23, r - 10, mReal.wBottom - 3},
                                    u"Enter values; tap result to solve.");
            Add(status_, FALSE);
        }
        Repaint(*this);
    }

    unsigned Page() const {
        return page_;
    }

    void SetBasis(unsigned basis) {
        basis_ = basis;
    }

    unsigned Basis() const {
        return basis_;
    }

    void Solve(unsigned index) {
        double a = 0, b = 0, c = 0, value = 0;
        bool valid = false;
        if (page_ == 0 && (index == 3 || index == 4)) {
            valid = Read(0, a) && Read(1, b) && Read(2, c) && a >= 0;
            value = -c * a * b / (100 * (basis_ ? 360 : 365));
            if (index == 4) {
                value -= c;
            }
        } else if (page_ == 5) {
            if (index == 0) {
                valid = Read(1, b) && Read(2, c);
                value = b * (1 - c / 100);
            } else if (index == 1) {
                valid = Read(0, a) && Read(2, c) && c != 100;
                if (valid) {
                    value = a / (1 - c / 100);
                }
            } else if (index == 2) {
                valid = Read(0, a) && Read(1, b) && b != 0;
                if (valid) {
                    value = (b - a) * 100 / b;
                }
            }
        } else if (page_ == 9 && (index == 4 || index == 5)) {
            double profit = 0;
            valid = Read(0, a) && Read(1, b) && Read(2, c) && Read(3, profit) && a > b &&
                    a > 0 && b >= 0 && c >= 0 && c + profit >= 0;
            if (valid) {
                value = (c + profit) / (a - b);
                if (index == 5) {
                    value *= a;
                }
            }
        }
        TCHAR result[24];
        if (!valid || !FormatNumber(value, result)) {
            Status(u"Invalid or missing input");
            trace("PEG econ invalid input\n");
            return;
        }
        fields_[index]->DataSet(result);
        Repaint(*fields_[index]);
        Status(u"Calculated");
        char line[24];
        unsigned n = 0;
        for (; result[n]; ++n) {
            line[n] = static_cast<char>(result[n]);
        }
        line[n] = 0;
        trace("PEG econ result ");
        trace(line);
        trace("\nPEG econ solved\n");
    }

    void ShowPlot() {
        double price, cost, fixed;
        if (page_ != 9 || !Read(0, price) || !Read(1, cost) || !Read(2, fixed) ||
            price <= cost || cost < 0 || fixed < 0) {
            Status(u"Enter PRC, VCU and FC first");
            return;
        }
        if (!plot_) {
            plot_ = new FinancialPlot({mReal.wLeft + 10, mReal.wTop + 287, mReal.wRight - 10,
                                       mReal.wBottom - 28});
            Add(plot_, FALSE);
        }
        plot_->Update(price, cost, fixed, fixed / (price - cost));
        Status(u"Break-even graph (zero profit)");
        Repaint(*this);
        trace("PEG econ plot\n");
    }

  private:
    unsigned page_ = NoPage, count_ = 0, basis_ = 0;
    PegString *fields_[7]{};
    PegPrompt *status_ = nullptr;
    FinancialPlot *plot_ = nullptr;

    bool Read(unsigned i, double &v) {
        return fields_[i] && ReadNumber(fields_[i]->DataGet(), v);
    }

    void Status(const TCHAR *text) {
        if (status_) {
            status_->SetText(text);
        }
    }
};

class FinancialFrame : public CPMainFrame {
  public:
    explicit FinancialFrame(const PegRect &r) : CPMainFrame(r, nullptr, menus, u"Econ") {
        SetColor(PCI_NORMAL, WHITE);
        auto *bar = new PegToolBar({0, 28, 319, 63});
        using CPPEG::ToolIcon;
        bar->AddButton(Catalog, ToolIcon::Main);
        bar->AddButton(Forward, ToolIcon::Run);
        bar->AddButton(CPPEG::SystemCut, ToolIcon::Cut);
        bar->AddButton(CPPEG::SystemCopy, ToolIcon::Copy);
        bar->AddButton(CPPEG::SystemPaste, ToolIcon::Paste);
        bar->AddButton(Options, ToolIcon::Common);
        AttachToolBar(bar);
        module_ = new FinancialModuleWindow(mClient);
        AttachModule(module_);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == OptionsDone && options_) {
            if (m.iData) {
                module_->SetBasis(options_->Basis());
            }
            Remove(options_, FALSE);
            delete options_;
            options_ = nullptr;
            Repaint(*this);
            trace("PEG econ options closed\n");
            return 0;
        }
        if (m.wType == PM_CLOSE && options_) {
            Remove(options_, FALSE);
            delete options_;
            options_ = nullptr;
        }
        return CPMainFrame::Message(m);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (options_) {
            return true;
        }
        if (id >= PageFirst && id < PageFirst + PageCount && Supported(id - PageFirst)) {
            last_ = id - PageFirst;
            module_->ShowPage(last_);
            SetStatusText(names[last_]);
            trace("PEG econ page opened\n");
        } else if (id == Catalog) {
            module_->ShowPage(NoPage);
            SetStatusText(u"Econ");
            trace("PEG econ catalog\n");
        } else if (id == Forward && last_ < NoPage) {
            module_->ShowPage(last_);
            SetStatusText(names[last_]);
            trace("PEG econ page opened\n");
        } else if (id == Options) {
            options_ = new FinanceOptions(module_->Basis());
            options_->AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
            Add(options_, FALSE);
            Repaint(*this);
            trace("PEG econ options opened\n");
        } else if (id == Plot) {
            module_->ShowPlot();
        } else if (id >= SolveFirst && id < SolveFirst + 7) {
            module_->Solve(id - SolveFirst);
        } else {
            return false;
        }
        return true;
    }

  private:
    FinancialModuleWindow *module_;
    FinanceOptions *options_ = nullptr;
    unsigned last_ = NoPage;
};

FinancialFrame *frame = nullptr;
} // namespace

void OpenEcon(PegPresentationManager *presentation) {
    if (!frame) {
        frame = new FinancialFrame(presentation->mClient);
    }
    if (!frame->Parent()) {
        presentation->Add(frame);
    }
    trace("PEG econ opened\n");
}
