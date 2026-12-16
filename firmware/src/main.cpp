// Crystal Creek bridge water-level gauge + weather station.
//
// Loop: wake on the RTC, take a reading (BME280 + ultrasonic + battery), and
// keep it in RAM. About once an hour, power the modem up, attach to Telstra
// NB-IoT / LTE-M, publish everything buffered over MQTT, power the modem off.
// Sleep in between. See README.md and docs/ for wiring and setup.
#include <Arduino.h>
#include <ArduinoLowPower.h>
#include <RTCZero.h>
#include <stdarg.h>

#include "config.h"
#include "log.h"
#include "sensors.h"
#include "uplink.h"
#include "watchdog.h"

namespace {
RTCZero rtc; // reads the same hardware RTC that ArduinoLowPower sleeps on

Reading buffer[READING_BUFFER_LEN];
size_t buffered = 0;

uint32_t bootRtc = 0;
uint8_t resetCause = 0;
int64_t utcOffset = 0;

uint32_t nextSample = 0;
uint32_t nextSend = 0;
bool floodMode = false;
int16_t lastSentDistance = kNoInt16;

uint32_t rtcNow() { return rtc.getEpoch(); }

void push(const Reading &r) {
  if (buffered == READING_BUFFER_LEN) {
    // Full: drop the oldest. Newest data matters most during a flood.
    memmove(buffer, buffer + 1, (READING_BUFFER_LEN - 1) * sizeof(Reading));
    buffered--;
  }
  buffer[buffered++] = r;
}

void dropOldest(size_t n) {
  if (n >= buffered) {
    buffered = 0;
    return;
  }
  memmove(buffer, buffer + n, (buffered - n) * sizeof(Reading));
  buffered -= n;
}

void blink(int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(80);
    digitalWrite(LED_BUILTIN, LOW);
    delay(150);
  }
}

uint32_t sampleInterval() { return floodMode ? FLOOD_SAMPLE_INTERVAL_S : SAMPLE_INTERVAL_S; }
uint32_t sendInterval() { return floodMode ? FLOOD_SEND_INTERVAL_S : SEND_INTERVAL_S; }

// Returns true if this reading should trigger an immediate upload.
bool updateFloodMode(const Reading &r) {
  if (r.distanceMm == kNoInt16) {
    return false;
  }
  bool high = FLOOD_DISTANCE_MM > 0 && r.distanceMm <= FLOOD_DISTANCE_MM;
  bool rising = lastSentDistance != kNoInt16 &&
                (lastSentDistance - r.distanceMm) >= FLOOD_RISE_MM;
  const bool wasFlood = floodMode;
  floodMode = high || rising;
  if (floodMode != wasFlood) {
    LOGF("flood mode %s (distance %d mm)\n", floodMode ? "ON" : "off", r.distanceMm);
  }
  return rising || (floodMode && !wasFlood);
}

void takeSample(uint32_t now, bool &sendNow) {
  const Reading r = sensorsRead(now);
  push(r);
  LOGF("sample: d=%d mm t=%d.%02d C rh=%u p=%lu Pa bat=%u mV (buffered %u)\n",
       r.distanceMm, r.tempCentiC / 100, abs(r.tempCentiC % 100),
       r.humidityCenti / 100, (unsigned long)r.pressurePa, r.batteryMv,
       (unsigned)buffered);
  if (updateFloodMode(r)) {
    sendNow = true;
  }
}

void upload(uint32_t now) {
  const float vbat = batteryVolts();
  const bool bufferNearlyFull = buffered >= (READING_BUFFER_LEN * 3) / 4;
  if (vbat < LOW_BATTERY_V && !bufferNearlyFull && !floodMode) {
    LOGF("battery %d mV below %d mV - skipping upload\n", (int)(vbat * 1000),
         (int)(LOW_BATTERY_V * 1000));
    return;
  }

  DeviceInfo info{now - bootRtc, resetCause, buffered};
  UplinkStatus status;
  const size_t sent = uplinkSend(buffer, buffered, rtcNow, info, utcOffset, status);
  if (sent > 0) {
    // Remember the newest delivered distance for rise detection.
    for (size_t i = sent; i-- > 0;) {
      if (buffer[i].distanceMm != kNoInt16) {
        lastSentDistance = buffer[i].distanceMm;
        break;
      }
    }
    dropOldest(sent);
    if (now - bootRtc < 3600) {
      blink(3); // install feedback for the first hour
    }
  }
}

void sleepUntil(uint32_t wakeAt) {
  const uint32_t now = rtcNow();
  if (wakeAt <= now) {
    return;
  }
  uint32_t seconds = wakeAt - now;
  // The RTC alarm has 1 s resolution; a very short sleep can set an alarm
  // that has already passed and never wake. Don't go below 3 s.
  if (seconds < 3) {
    seconds = 3;
  }
  Serial.flush();
#if BENCH_MODE
  // Stay awake so the USB serial monitor keeps working.
  for (uint32_t i = 0; i < seconds; i++) {
    delay(1000);
    watchdogFeed();
  }
#else
  watchdogPause();
  LowPower.sleep(seconds * 1000UL);
  watchdogResume();
#endif
}
} // namespace

void logf(const char *fmt, ...) {
  char buf[192];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  Serial.print(buf);
}

void setup() {
  resetCause = PM->RCAUSE.reg;
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  Serial.begin(115200);
#if BENCH_MODE
  for (int i = 0; i < 50 && !Serial; i++) delay(100);
#endif
  LOGF("\nCrystal Creek gauge %s, reset cause 0x%02x\n", FIRMWARE_VERSION, resetCause);

  watchdogBegin(WATCHDOG_TIMEOUT_S);
  // ArduinoLowPower keeps its own RTCZero instance for the wake alarm; set
  // that up first. Our instance must also be begun: RTCZero only issues a
  // hardware read request on an instance where begin() has run, otherwise
  // getEpoch() returns a stale value.
  LowPower.attachInterruptWakeup(RTC_ALARM_WAKEUP, nullptr, CHANGE);
  rtc.begin(false);
  bootRtc = rtcNow();

  sensorsBegin();
  modemProvision();
  watchdogFeed();

  // First reading and upload straight away: handy when installing.
  nextSample = bootRtc;
  nextSend = bootRtc;
}

void loop() {
  watchdogFeed();
  uint32_t now = rtcNow();
  bool sendNow = false;

  if (now >= nextSample) {
    takeSample(now, sendNow);
    nextSample = now + sampleInterval();
  }

  now = rtcNow();
  if (now >= nextSend || sendNow) {
    if (buffered > 0) {
      upload(now);
    }
    nextSend = rtcNow() + sendInterval();
  }

  // In flood mode, pull the next upload forward if needed.
  const uint32_t latestSend = rtcNow() + sendInterval();
  if (nextSend > latestSend) nextSend = latestSend;

  sleepUntil(nextSample < nextSend ? nextSample : nextSend);
}
