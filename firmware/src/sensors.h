#pragma once
#include <stdint.h>

// One sample. Integer fields keep the RAM buffer small; INT16_MIN /
// UINT16_MAX / 0 mean "no reading".
struct Reading {
  uint32_t rtcSeconds;   // monotonic RTC seconds at sample time
  int16_t distanceMm;    // sensor -> water surface, INT16_MIN if invalid
  int16_t tempCentiC;    // air temperature x100, INT16_MIN if invalid
  uint16_t humidityCenti; // %RH x100, UINT16_MAX if invalid
  uint32_t pressurePa;   // 0 if invalid
  uint16_t batteryMv;
};

constexpr int16_t kNoInt16 = INT16_MIN;
constexpr uint16_t kNoUint16 = UINT16_MAX;

void sensorsBegin();
// Takes a full reading. Air temperature is read first and used to correct
// the speed of sound for the ultrasonic distance.
Reading sensorsRead(uint32_t rtcSeconds);
float batteryVolts();
bool bmeAvailable();
