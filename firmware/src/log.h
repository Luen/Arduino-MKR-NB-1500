// Serial logging over USB. Writes are dropped when no host is connected, so
// it is safe to leave on in the field.
#pragma once
#include <Arduino.h>

void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define LOGLN(msg) Serial.println(msg)
#define LOGF(...) logf(__VA_ARGS__)
