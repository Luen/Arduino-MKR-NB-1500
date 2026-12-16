#include "watchdog.h"

#include <Arduino.h>

namespace {
constexpr uint8_t kGclkId = 5;
constexpr uint32_t kEarlyWarningSeconds = 8; // EWOFFSET 0xA = 8192 cycles @ 1024 Hz

volatile uint32_t ticksSinceFeed = 0;
uint32_t maxTicks = 37;
bool resetByWatchdog = false;

void sync() {
  while (WDT->STATUS.bit.SYNCBUSY) {
  }
}

void clearCounter() {
  sync();
  WDT->CLEAR.reg = WDT_CLEAR_CLEAR_KEY;
}

void enableWdt() {
  WDT->CTRL.reg = 0;
  sync();
  WDT->CONFIG.reg = WDT_CONFIG_PER(0xB);      // reset after 16384 cycles (~16 s)
  WDT->EWCTRL.reg = WDT_EWCTRL_EWOFFSET(0xA); // early warning after ~8 s
  WDT->INTFLAG.reg = WDT_INTFLAG_EW;
  WDT->INTENSET.reg = WDT_INTENSET_EW;
  clearCounter();
  WDT->CTRL.reg = WDT_CTRL_ENABLE;
  sync();
}
} // namespace

extern "C" void WDT_Handler(void) {
  WDT->INTFLAG.reg = WDT_INTFLAG_EW;
  if (++ticksSinceFeed < maxTicks) {
    clearCounter(); // not timed out yet: re-arm
  }
  // else: leave it alone and the WDT resets the chip ~8 s later
}

void watchdogBegin(uint32_t timeoutSeconds) {
  resetByWatchdog = (PM->RCAUSE.reg & PM_RCAUSE_WDT) != 0;
  maxTicks = timeoutSeconds / kEarlyWarningSeconds;
  if (maxTicks < 1) {
    maxTicks = 1;
  }

  // 32 kHz ultra-low-power oscillator / 32 = 1024 Hz on generator 5.
  GCLK->GENDIV.reg = GCLK_GENDIV_ID(kGclkId) | GCLK_GENDIV_DIV(4);
  GCLK->GENCTRL.reg = GCLK_GENCTRL_ID(kGclkId) | GCLK_GENCTRL_GENEN |
                      GCLK_GENCTRL_SRC_OSCULP32K | GCLK_GENCTRL_DIVSEL;
  while (GCLK->STATUS.bit.SYNCBUSY) {
  }
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_WDT | GCLK_CLKCTRL_CLKEN |
                      GCLK_CLKCTRL_GEN(kGclkId);

  NVIC_DisableIRQ(WDT_IRQn);
  NVIC_ClearPendingIRQ(WDT_IRQn);
  NVIC_SetPriority(WDT_IRQn, 0);
  NVIC_EnableIRQ(WDT_IRQn);

  ticksSinceFeed = 0;
  enableWdt();
}

void watchdogFeed() {
  ticksSinceFeed = 0;
  clearCounter();
}

void watchdogPause() {
  WDT->CTRL.reg = 0;
  sync();
}

void watchdogResume() {
  ticksSinceFeed = 0;
  enableWdt();
}

bool watchdogCausedLastReset() { return resetByWatchdog; }

// MKRNB calls this while it waits for network registration.
void mkr_nb_feed_watchdog() { watchdogFeed(); }
