# Crystal Creek bridge water-level gauge & weather station

A solar-powered station for the Crystal Creek bridge. It measures creek level
(ultrasonic, down to the water), air temperature, humidity and pressure. It
sends them over **Telstra NB-IoT / LTE-M** to a home server running
**Mosquitto → Node-RED → InfluxDB → Grafana** in Docker.

Built on an **Arduino MKR NB 1500** (SAMD21 + u-blox SARA-R410M-02B),
programmed with **PlatformIO**.

> **Status: untested.** The firmware compiles. The compose file passes
> `docker compose config`, and the Node-RED decode function was run against
> sample messages. But **the containers have never been started and the
> firmware has never run on the board**. See the testing checklist in
> [dev-docs/firmware.md](dev-docs/firmware.md#testing-checklist-hardware).

```
 ┌──────────── bridge ────────────┐                     ┌─────────── home (Odroid) ───────────┐
 │ 3 W panel → CN3065 → LiPo      │                     │                                     │
 │            │                   │   Telstra NB-IoT    │  Mosquitto ─► Node-RED ─► InfluxDB  │
 │      MKR NB 1500 ──────────────┼──── MQTT/TCP ──────►│     :1883                     │     │
 │       │      │                 │   (router forward)  │                            Grafana  │
 │    BME280  ultrasonic ↓ water  │                     │                              :3300  │
 └────────────────────────────────┘                     └─────────────────────────────────────┘
```

## What's here

| Path | |
|---|---|
| [`firmware/`](firmware) | PlatformIO firmware: sample every 15 min, buffer, upload hourly, sleep. Flood mode speeds this up when the water's high or rising |
| [`server/`](server) | `docker-compose.yml` for Mosquitto, Node-RED, InfluxDB 2.7, Grafana (+ optional Cloudflare DDNS), with setup, test and backup scripts |
| [`docs/wiring.md`](docs/wiring.md) | **Wiring:** parts list, pin map, diagram, power, enclosure, mounting |
| [`docs/modem-at-commands.md`](docs/modem-at-commands.md) | Telstra modem setup and AT-command cheat sheet |
| [`docs/payload.md`](docs/payload.md) | MQTT message format and how it lands in InfluxDB |
| [`dev-docs/deploy.md`](dev-docs/deploy.md) | **Deploying the server on the Odroid**, router/DNS, backups |
| [`dev-docs/firmware.md`](dev-docs/firmware.md) | Building, flashing, design notes, testing |
| [`docs/reference/`](docs/reference) | Telstra's MKR NB 1500 starter guide; a u-blox AT manual (not the SARA-R4 one, see notes) |
| [`examples/arduino-ide/`](examples/arduino-ide) | The original MKRNB example sketches |
| [`AGENTS.md`](AGENTS.md) | Notes for AI coding agents working on this repo |

## Quick start

1. **Wire it up:** [docs/wiring.md](docs/wiring.md).
2. **Server:** on the Odroid,
   ```bash
   git clone https://github.com/Luen/Arduino-MKR-NB-1500.git crystal-creek
   cd crystal-creek/server && cp .env.example .env && ./scripts/setup.sh
   docker compose up -d && ./scripts/test-publish.sh
   ```
   Then forward the MQTT port on your router ([dev-docs/deploy.md](dev-docs/deploy.md)).
3. **Firmware:**
   ```bash
   cd firmware
   cp include/secrets.example.h include/secrets.h   # broker host, MQTT password from setup.sh, APN
   pio run -e gauge_bench -t upload && pio device monitor
   ```
   Once the bench test uploads, flash `-e gauge` for the field.

## About the MKR NB 1500

The board pairs a SAMD21 Cortex-M0+ (3.3 V logic, **not 5 V tolerant**) with
a u-blox SARA-R410M-02B LTE Cat-M1/NB-IoT modem and an ECC508 crypto chip.
It has a LiPo charger (BQ24195L), 8 digital I/O, 7 analog inputs, I²C, SPI and
UART. It takes a micro-SIM, and needs a LiPo connected to supply the modem's
current peaks.

## History

This repo replaces earlier, unfinished attempts at the same project, now
archived:

- [weather-station-water-guage-arduino](https://github.com/Luen/weather-station-water-guage-arduino): first Arduino sketches
- [weather-station-water-guage-MQTT](https://github.com/Luen/weather-station-water-guage-MQTT): first Docker stack
- [weather-station-water-guage-server](https://github.com/Luen/weather-station-water-guage-server): Next.js front end idea
- [weather-station-dck-shelter](https://github.com/Luen/weather-station-dck-shelter): e-paper display / DFRobot weather-kit sketches for another site

## Resources

- [MKRNB library](https://github.com/arduino-libraries/MKRNB)
- [Telstra's MKR NB 1500 + Mosquitto example](https://github.com/telstra/arduino-mkr-nb-1500-mosquitto)
- [Digital Matter: suggested 4G settings for Australia](https://support.digitalmatter.com/en_US/lte-mnb-iot/australia-suggested-4g-settings)
- Flood thresholds: the Bureau of Meteorology's minor/moderate/major classification (summarised in the archived server repo) is a good model for the Grafana water-level colours
