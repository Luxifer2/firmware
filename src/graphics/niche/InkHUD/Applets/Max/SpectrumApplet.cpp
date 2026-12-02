#include "configuration.h"

#if defined(MESHTASTIC_INCLUDE_INKHUD) && defined(T_DECK_MAX)

#include "./SpectrumApplet.h"

#include "PowerFSM.h"
#include "mesh/RadioLibInterface.h"
#include "mesh/Throttle.h"

using namespace NicheGraphics;

static constexpr uint32_t SWEEP_INTERVAL_MS = 3000;
static constexpr uint32_t SESSION_MS = 3 * 60 * 1000; // then it pauses by itself, so the mesh is not left half deaf
static constexpr uint8_t SAMPLES_PER_BIN = 4;
static constexpr uint32_t FULL_REFRESH_EVERY = 20; // fast refreshes leave ghosts on e-ink

InkHUD::SpectrumApplet::SpectrumApplet() : concurrency::OSThread("SpectrumApplet")
{
    OSThread::disable();
}

void InkHUD::SpectrumApplet::txt(int x, int y, const char *text, int font, int align, int valign, uint16_t color)
{
    setFont(font == MaxUi::SMALL ? fontSmall : (font == MaxUi::MEDIUM ? fontMedium : fontLarge));
    setTextColor(color);
    HorizontalAlignment ha = LEFT;
    if (align == MaxUi::CENTER)
        ha = CENTER;
    else if (align == MaxUi::RIGHT)
        ha = RIGHT;
    printAt(x, y, text, ha, valign == MaxUi::MIDDLE ? MIDDLE : TOP);
    setTextColor(BLACK);
}

void InkHUD::SpectrumApplet::start()
{
    data.running = true;
    sessionStart = millis();
    OSThread::enabled = true;
    setIntervalFromNow(500); // let the screen show up before the first sweep
}

void InkHUD::SpectrumApplet::onForeground()
{
    start();
}

void InkHUD::SpectrumApplet::onBackground()
{
    data.running = false;
    OSThread::disable();
}

int32_t InkHUD::SpectrumApplet::runOnce()
{
    if (!data.running || !isForeground()) {
        data.running = false;
        return OSThread::disable();
    }
    if (!Throttle::isWithinTimespanMs(sessionStart, SESSION_MS)) {
        data.running = false;
        requestUpdate(Drivers::EInk::UpdateTypes::FAST);
        return OSThread::disable();
    }

    RadioLibInterface *radio = RadioLibInterface::instance;
    data.radioReady = radio != nullptr;
    if (radio != nullptr) {
        int16_t sweep[MaxUi::SPECTRUM_BINS];
        const uint32_t t0 = millis();
        // false when a frame is arriving or leaving: skip this round rather than cut it off
        if (radio->sweepRssi(MaxUi::SPECTRUM_FROM_MHZ, MaxUi::SPECTRUM_STEP_MHZ, MaxUi::SPECTRUM_BINS, SAMPLES_PER_BIN, sweep)) {
            data.sweepMs = millis() - t0;
            for (int i = 0; i < MaxUi::SPECTRUM_BINS; i++) {
                data.cur[i] = sweep[i];
                if (!data.hasData || sweep[i] > data.peak[i])
                    data.peak[i] = sweep[i];
            }
            data.hasData = true;
            data.sweeps++;
        }
        data.meshMHz = radio->getFreq();
    }

    // Watching the screen counts as using the device: no light sleep halfway through a session
    powerFSM.trigger(EVENT_INPUT);
    requestUpdate(++updates % FULL_REFRESH_EVERY == 0 ? Drivers::EInk::UpdateTypes::FULL
                                                       : Drivers::EInk::UpdateTypes::FAST);
    return SWEEP_INTERVAL_MS;
}

void InkHUD::SpectrumApplet::onRender(bool full)
{
    (void)full;
    data.intervalS = SWEEP_INTERVAL_MS / 1000;
    const uint32_t elapsed = millis() - sessionStart;
    data.leftS = elapsed < SESSION_MS ? (SESSION_MS - elapsed) / 1000 : 0;
    MaxUi::renderSpectrum(*this, width(), height(), data);
}

bool InkHUD::SpectrumApplet::onTouchPoint(uint16_t x, uint16_t y, bool longPress)
{
    if (longPress)
        return false;

    // The hexagon in the title brings you home
    if (x < 44 && y < 44) {
        inkhud->showApplet(MaxUi::A_HOME);
        return true;
    }

    if (MaxUi::spectrumButtonAt(width(), x, y)) {
        if (data.running) {
            data.running = false;
            OSThread::disable();
        } else {
            start();
        }
        requestUpdate(Drivers::EInk::UpdateTypes::FAST);
        return true;
    }

    // Tap on the graph: forget the peaks, keep the last sweep
    if (MaxUi::spectrumPlotAt(width(), height(), x, y)) {
        for (int i = 0; i < MaxUi::SPECTRUM_BINS; i++)
            data.peak[i] = data.cur[i];
        requestUpdate(Drivers::EInk::UpdateTypes::FAST);
        return true;
    }
    return false;
}

#endif
