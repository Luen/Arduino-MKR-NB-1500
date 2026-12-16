#include "sensors.h"

#include <Adafruit_BME280.h>
#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "log.h"
#include "watchdog.h"

namespace {
Adafruit_BME280 bme;
bool bmeOk = false;

void sensorPower(bool on) {
#if PIN_SENSOR_POWER >= 0
  const bool level = SENSOR_POWER_ACTIVE_LOW ? !on : on;
  digitalWrite(PIN_SENSOR_POWER, level ? HIGH : LOW);
#else
  (void)on;
#endif
}

bool startBme() {
  bmeOk = bme.begin(BME280_I2C_ADDRESS, &Wire);
  if (bmeOk) {
    // Forced mode: the BME280 sleeps (<1 uA) between our requests.
    bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X2,
                    Adafruit_BME280::SAMPLING_X16, Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::FILTER_OFF);
  }
  return bmeOk;
}

// One ping. Returns the echo pulse length in microseconds, 0 on timeout.
unsigned long pingUs() {
  digitalWrite(PIN_US_TRIG, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_US_TRIG, HIGH);
  delayMicroseconds(20); // JSN-SR04T wants >10 us; some clones need ~20
  digitalWrite(PIN_US_TRIG, LOW);
  // 40 ms covers ~6.8 m round trip at 40 C.
  return pulseIn(PIN_US_ECHO, HIGH, 40000UL);
}

int16_t readDistanceMm(float airTempC) {
  sensorPower(true);
  delay(US_WARMUP_MS);

  // Speed of sound in air, mm/us: 0.3313 + 0.000606 * T(C).
  const float mmPerUs = 0.3313f + 0.000606f * airTempC;

  int16_t samples[US_PINGS];
  int good = 0;
  for (int i = 0; i < US_PINGS; i++) {
    const unsigned long us = pingUs();
    if (us > 0) {
      const float mm = us * mmPerUs / 2.0f;
      if (mm >= US_MIN_MM && mm <= US_MAX_MM) {
        samples[good++] = (int16_t)(mm + 0.5f);
      }
    }
    delay(70); // let echoes die away (the JSN-SR04T needs >= 50 ms)
  }
  sensorPower(false);
  // Don't back-power the sensor through the trigger line while it's off.
  digitalWrite(PIN_US_TRIG, LOW);

  // Need a majority of good pings to trust the median.
  if (good < (US_PINGS / 2) + 1) {
    LOGF("ultrasonic: only %d/%d valid pings\n", good, US_PINGS);
    return kNoInt16;
  }
  // Insertion sort, then median.
  for (int i = 1; i < good; i++) {
    int16_t v = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > v) {
      samples[j + 1] = samples[j];
      j--;
    }
    samples[j + 1] = v;
  }
  return samples[good / 2];
}
} // namespace

void sensorsBegin() {
  pinMode(PIN_US_TRIG, OUTPUT);
  digitalWrite(PIN_US_TRIG, LOW);
  pinMode(PIN_US_ECHO, INPUT);
#if PIN_SENSOR_POWER >= 0
  pinMode(PIN_SENSOR_POWER, OUTPUT);
#endif
  sensorPower(false);

  analogReadResolution(12);
  Wire.begin();
  if (!startBme()) {
    LOGLN("BME280 not found - check wiring and BME280_I2C_ADDRESS");
  }
}

bool bmeAvailable() { return bmeOk; }

float batteryVolts() {
  // Average a few samples; the divider is high impedance.
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(ADC_BATTERY);
  }
  return (sum / 8.0f) * BATTERY_FULL_SCALE_V / 4095.0f;
}

Reading sensorsRead(uint32_t rtcSeconds) {
  Reading r;
  r.rtcSeconds = rtcSeconds;
  r.tempCentiC = kNoInt16;
  r.humidityCenti = kNoUint16;
  r.pressurePa = 0;

  if (!bmeOk) {
    startBme(); // retry each time; a loose connector may have reseated
  }
  float airTemp = 20.0f; // fallback for sound-speed correction
  if (bmeOk && bme.takeForcedMeasurement()) {
    const float t = bme.readTemperature();
    const float h = bme.readHumidity();
    const float p = bme.readPressure();
    if (!isnan(t) && t > -40 && t < 85) {
      r.tempCentiC = (int16_t)lroundf(t * 100);
      airTemp = t;
    }
    if (!isnan(h) && h >= 0 && h <= 100) {
      r.humidityCenti = (uint16_t)lroundf(h * 100);
    }
    if (!isnan(p) && p > 30000 && p < 110000) {
      r.pressurePa = (uint32_t)lroundf(p);
    }
  } else {
    bmeOk = false;
  }

  watchdogFeed();
  r.distanceMm = readDistanceMm(airTemp);
  r.batteryMv = (uint16_t)lroundf(batteryVolts() * 1000);
  return r;
}
