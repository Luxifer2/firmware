#pragma once

#include "configuration.h"

#if defined(MESHTASTIC_INCLUDE_INKHUD) && defined(T_DECK_MAX)

/*

    Spectrum screen of the T-Deck Max: RSSI across 863-870 MHz in 125 kHz bins, with the peaks held.
    The LoRa radio does the measuring, so the mesh is deaf during each sweep: sweeps run only while
    the screen is shown, and pause by themselves after a few minutes. The drawing is in MaxUi.h

*/

#include "concurrency/OSThread.h"
#include "graphics/niche/InkHUD/Applet.h"

#include "./MaxUi.h"

namespace NicheGraphics::InkHUD
{

class SpectrumApplet : public Applet, public concurrency::OSThread
{
  public:
    SpectrumApplet();
    void onRender(bool full) override;
    void onForeground() override;
    void onBackground() override;
    bool onTouchPoint(uint16_t x, uint16_t y, bool longPress) override;

    // Canvas interface used by the drawing code in MaxUi.h
    using Applet::drawPixel;
    void txt(int x, int y, const char *text, int font, int align, int valign, uint16_t color);

  protected:
    int32_t runOnce() override;

  private:
    void start();

    MaxUi::Spectrum data;
    uint32_t sessionStart = 0;
    uint32_t updates = 0; // screen updates since the last full refresh
};

} // namespace NicheGraphics::InkHUD

#endif
