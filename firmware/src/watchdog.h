// Long-period watchdog for the SAMD21.
//
// The SAMD21 hardware watchdog tops out at ~16 s, but some modem operations
// (network attach, AT+CPWROFF) legitimately block for longer. This runs the
// WDT with an early-warning interrupt every ~8 s; the ISR re-arms it until
// `timeoutSeconds` has passed without watchdogFeed(), then lets it reset.
//
// Uses GCLK generator 5 so it doesn't fight RTCZero / ArduinoLowPower,
// which own generator 2.
#pragma once
#include <stdint.h>

void watchdogBegin(uint32_t timeoutSeconds);
void watchdogFeed();
void watchdogPause();  // call before a long sleep
void watchdogResume(); // and after waking
bool watchdogCausedLastReset();
