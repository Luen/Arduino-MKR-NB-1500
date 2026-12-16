// Station configuration. Anything here can be overridden from platformio.ini
// with build_flags, e.g.  -DSAMPLE_INTERVAL_S=600
//
// Credentials (APN user, MQTT password, broker host) live in secrets.h,
// which is git-ignored. Copy secrets.example.h to secrets.h to start.
#pragma once

#define FIRMWARE_VERSION "1.0.0"

// ---------------------------------------------------------------- timing
#ifndef BENCH_MODE
#define BENCH_MODE 0
#endif

#if BENCH_MODE
#define DEFAULT_SAMPLE_INTERVAL_S 30
#define DEFAULT_SEND_INTERVAL_S 120
#else
#define DEFAULT_SAMPLE_INTERVAL_S (15 * 60) // take a reading every 15 min
#define DEFAULT_SEND_INTERVAL_S (60 * 60)   // radio up once an hour
#endif

#ifndef SAMPLE_INTERVAL_S
#define SAMPLE_INTERVAL_S DEFAULT_SAMPLE_INTERVAL_S
#endif
#ifndef SEND_INTERVAL_S
#define SEND_INTERVAL_S DEFAULT_SEND_INTERVAL_S
#endif

// "Flood mode": when the water is close to the sensor (high water) or rising
// fast, sample and send more often. Distances are sensor -> water surface.
#ifndef FLOOD_DISTANCE_MM
#define FLOOD_DISTANCE_MM 0 // 0 disables; e.g. 1500 = within 1.5 m of the sensor
#endif
#ifndef FLOOD_RISE_MM
#define FLOOD_RISE_MM 150 // water rose this much since the last upload
#endif
#ifndef FLOOD_SAMPLE_INTERVAL_S
#define FLOOD_SAMPLE_INTERVAL_S (5 * 60)
#endif
#ifndef FLOOD_SEND_INTERVAL_S
#define FLOOD_SEND_INTERVAL_S (15 * 60)
#endif

// Skip radio uploads (keep buffering) when the battery is this low, unless the
// buffer is about to overflow. Protects the LiPo through a run of cloudy days.
#ifndef LOW_BATTERY_V
#define LOW_BATTERY_V 3.45f
#endif

// Readings kept in RAM while waiting to send (192 x 15 min = 2 days).
#ifndef READING_BUFFER_LEN
#define READING_BUFFER_LEN 192
#endif
// Readings per MQTT message.
#ifndef READINGS_PER_MESSAGE
#define READINGS_PER_MESSAGE 12
#endif

// ---------------------------------------------------------------- pins
// Ultrasonic sensor in trigger/echo mode (JSN-SR04T / AJ-SR04M "mode 1").
#ifndef PIN_US_TRIG
#define PIN_US_TRIG 5
#endif
#ifndef PIN_US_ECHO
#define PIN_US_ECHO 6
#endif
// Switches the ultrasonic sensor's supply through a high-side P-MOSFET.
// Set to -1 if the sensor is powered permanently.
#ifndef PIN_SENSOR_POWER
#define PIN_SENSOR_POWER 7
#endif
#ifndef SENSOR_POWER_ACTIVE_LOW
#define SENSOR_POWER_ACTIVE_LOW 1 // P-MOSFET gate: LOW = on
#endif

// ---------------------------------------------------------------- sensors
#ifndef BME280_I2C_ADDRESS
#define BME280_I2C_ADDRESS 0x76 // 0x77 if the module's SDO pin is pulled high
#endif

// Valid ultrasonic range. JSN-SR04T: ~250-4500 mm. AJ-SR04M: ~200-4500 mm.
#ifndef US_MIN_MM
#define US_MIN_MM 200
#endif
#ifndef US_MAX_MM
#define US_MAX_MM 6000
#endif
#ifndef US_PINGS
#define US_PINGS 7 // median of N pings
#endif
#ifndef US_WARMUP_MS
#define US_WARMUP_MS 400 // after switching the sensor on
#endif

// Battery: MKR boards read the LiPo through an on-board divider on ADC_BATTERY.
// 4.3 V full scale is Arduino's figure; check against a multimeter and adjust.
#ifndef BATTERY_FULL_SCALE_V
#define BATTERY_FULL_SCALE_V 4.3f
#endif

// ---------------------------------------------------------------- modem
// u-blox SARA-R410M-02B. MNO profile 4 = Telstra (100 is "standard Europe").
#ifndef MODEM_MNO_PROFILE
#define MODEM_MNO_PROFILE 4
#endif
// +URAT: "8" NB-IoT only, "7" LTE-M only, "8,7" NB-IoT preferred then LTE-M.
#ifndef MODEM_RAT
#define MODEM_RAT "8,7"
#endif
#ifndef NETWORK_ATTACH_TIMEOUT_MS
#define NETWORK_ATTACH_TIMEOUT_MS (180UL * 1000UL)
#endif

// ---------------------------------------------------------------- watchdog
// Hard reset if the main loop hasn't checked in for this long.
#ifndef WATCHDOG_TIMEOUT_S
#define WATCHDOG_TIMEOUT_S 300
#endif
