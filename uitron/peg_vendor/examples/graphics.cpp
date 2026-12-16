/* Adapted from examples/graphics/graphics.cpp, Extended Graphics Sample.
 * Copyright (c) 2000 KADAK Products Ltd., Vancouver, B.C., Canada.
 * Includes material licensed from Swell Software, Inc.
 * Copyright (c) 1997-2000 Swell Software, Inc. All rights reserved.
 * Use subject to the supplied KADAK Products Ltd. Software License Agreement.
 * Original GraphicsWin drawing routine retained; PegTitle is not in PEG 1.0.
 */
#include <gui/peg/peg.hpp>

extern "C" void trace(const char *);

class GraphicsWin : public PegDecoratedWindow {
  public:
    explicit GraphicsWin(const PegRect &rect) : PegDecoratedWindow(rect, FF_THICK) {
    }

    void Draw() override {
        BeginDraw();
        PegWindow::Draw();
        PegRect OldClip = mClip;
        mClip &= mClient;
        PegPoint PolyPoints[10];

        PegColor PolyColor(LIGHTGRAY, LIGHTGRAY, CF_FILL);
        Line(mClient.wLeft, mClient.wTop, mClient.wRight, mClient.wBottom, PolyColor, 10);
        Line(mClient.wLeft, mClient.wBottom, mClient.wRight, mClient.wTop, PolyColor, 10);
        SIGNED Radius = mClient.Width() / 6;
        SIGNED iStep = mClient.Height() / 3;

        Screen()->PatternLine(this, mClient.wLeft, mClient.wTop + iStep, mClient.wRight,
                              mClient.wBottom - iStep, PolyColor, 4, 0xf0f0f0f0);
        Screen()->PatternLine(this, mClient.wLeft, mClient.wBottom - iStep, mClient.wRight,
                              mClient.wTop + iStep, PolyColor, 4, 0xf0f0f0f0);

        SIGNED xCenter = (mClient.wLeft + mClient.wRight) / 2;
        SIGNED yCenter = (mClient.wTop + mClient.wBottom) / 2;

        PolyPoints[0].x = xCenter - Radius;
        PolyPoints[0].y = mClient.wBottom - 1;
        PolyPoints[1].x = xCenter;
        PolyPoints[1].y = mClient.wBottom - iStep - 1;
        PolyPoints[2].x = xCenter + Radius;
        PolyPoints[2].y = mClient.wBottom - 1;
        PolyPoints[3] = PolyPoints[0];
        PolyColor.Set(GREEN, GREEN, CF_FILL);
        Screen()->Polygon(this, PolyPoints, 4, PolyColor);

        PolyPoints[0].y = mClient.wTop + 1;
        PolyPoints[1].y = mClient.wTop + iStep + 1;
        PolyPoints[2].y = mClient.wTop + 1;
        PolyPoints[3] = PolyPoints[0];
        PolyColor.Set(GREEN, GREEN, CF_FILL);
        Screen()->Polygon(this, PolyPoints, 4, PolyColor);

        Radius = mClient.Width() / 5;
        iStep = Radius / 3;
        PolyColor.Set(RED, RED, CF_FILL);
        PolyPoints[0].x = xCenter - iStep;
        PolyPoints[0].y = yCenter - Radius;
        PolyPoints[1].x = xCenter + iStep;
        PolyPoints[1].y = yCenter - Radius;
        PolyPoints[2].x = xCenter + Radius;
        PolyPoints[2].y = yCenter - iStep;
        PolyPoints[3].x = xCenter + Radius;
        PolyPoints[3].y = yCenter + iStep;
        PolyPoints[4].x = xCenter + iStep;
        PolyPoints[4].y = yCenter + Radius;
        PolyPoints[5].x = xCenter - iStep;
        PolyPoints[5].y = yCenter + Radius;
        PolyPoints[6].x = xCenter - Radius;
        PolyPoints[6].y = yCenter + iStep;
        PolyPoints[7].x = xCenter - Radius;
        PolyPoints[7].y = yCenter - iStep;
        PolyPoints[8] = PolyPoints[0];
        Screen()->Polygon(this, PolyPoints, 9, PolyColor);
        Radius = mClient.Width() / 8;
        PolyColor.Set(WHITE, BLACK, CF_FILL);
        Screen()->Circle(this, xCenter, yCenter, Radius, PolyColor, 1 + Radius / 8);
        mClip = OldClip;
        EndDraw();
        trace("PEG graphics drawn\n");
    }
};

PegWindow *CreateGraphicsDemo(const PegRect &rect) {
    return new GraphicsWin(rect);
}
