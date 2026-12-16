#pragma once

class L16Screen : public PegScreen {
  public:
    L16Screen(const PegRect &r);
    void BeginDraw(PegThing *) override;
    void EndDraw() override;
    void BeginDraw(PegThing *, PegBitmap *) override;
    void EndDraw(PegBitmap *) override;

    void PlotPointView(SIGNED x, SIGNED y, COLORVAL c) override {
        pixel(x, y, c);
    }

    void SetPointerType(UCHAR) override {
    }

    void HidePointer() override {
    }

    void SetPointer(PegPoint) override {
    }

    void Capture(PegCapture *, PegRect &) override;

    void SetPalette(SIGNED, SIGNED, const UCHAR *) override {
    }

    UCHAR *GetPalette(DWORD *n) override {
        *n = 0;
        return nullptr;
    }

    void ResetPalette() override {
    }

    PegBitmap *CreateBitmap(SIGNED, SIGNED) override;
    void flush(PegRect r);

  protected:
    void DrawTextView(PegPoint, const TCHAR *, PegColor &, PegFont *, SIGNED,
                      PegRect &) override;
    void LineView(SIGNED, SIGNED, SIGNED, SIGNED, PegRect &, PegColor, SIGNED) override;
    void BitmapView(const PegPoint, const PegBitmap *, const PegRect &) override;
    void RectMoveView(PegThing *, const PegRect &, SIGNED, SIGNED) override;
    void HorizontalLine(SIGNED, SIGNED, SIGNED, COLORVAL, SIGNED) override;
    void VerticalLine(SIGNED, SIGNED, SIGNED, COLORVAL, SIGNED) override;
    void HorizontalLineXOR(SIGNED, SIGNED, SIGNED) override;
    void VerticalLineXOR(SIGNED, SIGNED, SIGNED) override;

    COLORVAL GetPixelView(SIGNED x, SIGNED y) override {
        return mpScanPointers[y][x];
    }

  private:
    COLORVAL *rows[528];
    void pixel(int x, int y, COLORVAL c);
};
