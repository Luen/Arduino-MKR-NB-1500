# Firmware development

PlatformIO project in [`firmware/`](../firmware), Arduino framework on the
`mkrnb1500` board (SAMD21G18A Cortex-M0+, 256 KB flash, 32 KB RAM).

## Build and flash

```bash
pip install platformio          # or the PlatformIO VS Code extension
cd firmware
cp include/secrets.example.h include/secrets.h   # then fill it in
pio run                         # builds env "gauge"
pio run -e gauge -t upload      # flash over USB
pio device monitor              # 115200 baud
```

| Env | What it is |
|---|---|
| `gauge` | Production: sample every 15 min, upload hourly, sleeps in standby |
| `gauge_bench` | Same code, sample every 30 s, upload every 2 min. Stays awake so the USB serial monitor keeps working |
| `at_passthrough` | USB ↔ modem bridge for typing AT commands ([docs/modem-at-commands.md](../docs/modem-at-commands.md)) |

Without `include/secrets.h` it still builds, against the placeholder values,
with a `#warning`. That's handy for compile checks.

**Uploading to a sleeping board:** in standby the USB port is gone, so the
upload can't find it. **Double-tap the reset button**. The LED pulses, the
bootloader stays on a COM port, and then you can upload.

**Windows:** if a build fails with "Filename too long" or missing headers,
your checkout path is too deep for PlatformIO's `.pio` folder. Clone
somewhere short, or point the workspace elsewhere:
`set PLATFORMIO_WORKSPACE_DIR=C:\pio-ws`.

## Layout

```
firmware/
  platformio.ini         envs + pinned library versions
  include/config.h       every tunable (timing, pins, thresholds, modem); all #ifndef so build_flags can override
  include/secrets.example.h   template for the git-ignored secrets.h
  src/main.cpp           schedule: sample → buffer → upload → sleep; flood mode; low-battery skip
  src/sensors.cpp        BME280 (forced mode), ultrasonic (median of 7, speed-of-sound corrected), battery ADC
  src/uplink.cpp         modem provisioning, NB-IoT attach, MQTT publish (QoS 1), modem power-off
  src/watchdog.cpp       5-minute watchdog built on the 16 s hardware WDT
  src/tools/at_passthrough.cpp
```

## Design decisions (and why)

- **Modem fully off between uploads.** The MKRNB library's `NB.begin()`
  re-attaches from scratch every time (it does `AT+CFUN=0` then `=1`), so
  keeping the modem registered in PSM wouldn't save the attach. Powering it
  off (`AT+CPWROFF`) is simple and draws almost nothing. Each upload costs a
  fresh attach, about 30–90 s on NB-IoT. Possible improvement: drive `+CPSMS`
  directly and keep the PDP context, which needs replacing `NB.begin()`.
- **QoS 1, and readings are dropped only after the PUBACK.** `MqttClient::endMessage()`
  blocks until the broker acks a QoS 1 publish. Only then does `main.cpp`
  drop those readings from the buffer. Readings carry a UTC `ts` from the
  network clock (`AT+CCLK`, read at the same moment as the RTC). The offset is
  only updated on more than 2 s of drift, so a re-send normally overwrites in
  InfluxDB instead of duplicating.
- **Ages and timestamps.** The RTC is used only as a monotonic seconds
  counter (`millis()` stops in standby). `main.cpp` must `rtc.begin(false)`
  its own RTCZero instance: RTCZero only issues a hardware read request on
  an instance where `begin()` ran, so reading through an un-begun instance
  returns a frozen clock. ArduinoLowPower has a separate instance for the
  wake alarm. Sleeps are at least 3 s, because the alarm has 1 s resolution. `utcOffset` maps it to UTC once the
  network has given us the time. Until then the server uses
  receive time minus `a` (age).
- **Watchdog on GCLK5.** RTCZero/ArduinoLowPower own GCLK2, and Adafruit
  SleepyDog also uses GCLK2. Using both breaks the RTC, so SleepyDog isn't
  used. `watchdog.cpp` runs the WDT from OSCULP32K/32 on GCLK5, with an
  early-warning interrupt every 8 s. The ISR re-arms it until
  `WATCHDOG_TIMEOUT_S` (300 s) passes without a `watchdogFeed()`. This is
  needed because `AT+CPWROFF` alone can block for 40 s, past the hardware's
  16 s maximum. It's paused around `LowPower.sleep()`. MKRNB's weak
  `mkr_nb_feed_watchdog()` hook is overridden to feed it during registration;
  `NB.setTimeout()` bounds that loop.
- **Flood mode.** If the distance is at or below `FLOOD_DISTANCE_MM` (off by
  default), or the water has risen `FLOOD_RISE_MM` since the last upload, the
  station uploads straight away and switches to 5 min sampling / 15 min
  uploads.
- **Low battery.** Below `LOW_BATTERY_V` it keeps sampling but skips uploads,
  unless the buffer is ¾ full or it's in flood mode.
- **No `while(1)` on errors.** Every failure path returns and retries on the
  next cycle. A missing BME280 is retried on each sample.

## Board facts worth knowing

From `framework-arduino-samd/variants/mkrnb1500/variant.{h,cpp}`:

- I²C: SDA = D11, SCL = D12. The BQ24195L charger IC is on the same bus at 0x6B.
- Serial1: RX = D13, TX = D14 (free). `SerialSARA` = Serial2, wired to the modem.
- `ADC_BATTERY` (pin 32, PB09) reads the LiPo through an on-board divider.
  `initVariant()` uses it at boot to decide whether to enable charging.
- `SARA_PWR_ON` = 35, `SARA_RESETN` = 31. Don't use the reset pin. The core
  comments warn it can leave the modem unrecoverable; MKRNB only uses it in
  `hardReset()`.
- No SoftwareSerial on SAMD (the old sketches used it).

## Testing checklist (hardware)

Nothing here has run on hardware yet. Before trusting it:

1. `gauge_bench` on the desk with USB + LiPo. Check the sample lines and that
   an upload reaches the server (`docker compose logs -f mosquitto`).
2. Unplug the antenna and check that the attach fails cleanly, the readings
   stay buffered, and the next cycle sends them.
3. Leave `gauge` running overnight on battery only, measuring current. Check
   `reset_cause` in Grafana; 32 (0x20) means the watchdog fired.
4. Cover the ultrasonic sensor with a board at a known distance and check the
   reading within ±1 cm.

## Libraries (pinned in platformio.ini)

MKRNB 1.6, ArduinoMqttClient 0.1.8, RTCZero 1.6, Arduino Low Power 1.2.2,
Adafruit BME280 2.x, ArduinoJson 7.x.

## Old Arduino-IDE sketches

`examples/arduino-ide/` keeps the original MKRNB example sketches (network
scan, web client, SMS, GPRS test, RAT chooser, passthrough), for quick checks
from the Arduino IDE. The archived repos (see the README) hold the earlier
attempts at this project.
