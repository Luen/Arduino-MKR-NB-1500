# AGENTS.md

Notes for AI coding agents (and humans) working on this repo. Read the linked
docs before changing the matching area.

> **This is a living document. Keep it current.** When you change the repo,
> update this file in the same commit:
>
> - **Add** what the next agent would need: new commands, pins, gotchas,
>   decisions and their reasons, and things you verified on real hardware.
> - **Fix** anything you find to be wrong.
> - **Remove** anything stale or redundant: features that no longer exist,
>   resolved caveats, text that duplicates the linked docs.
>
> Keep it short. Detail belongs in `docs/` and `dev-docs/`; this file is the
> map and the list of traps. The same goes for the linked docs: if your change
> makes one of them wrong, fix it.

## What this is

A solar-powered Arduino MKR NB 1500 station on the Crystal Creek bridge. It
measures water level (ultrasonic) and weather (BME280) and uploads over
Telstra NB-IoT/LTE-M via MQTT to a home Odroid running Mosquitto → Node-RED →
InfluxDB → Grafana in Docker.

## Where to read first

| Task | Read |
|---|---|
| Deploying or changing the server stack | [dev-docs/deploy.md](dev-docs/deploy.md) |
| Building, flashing or changing firmware | [dev-docs/firmware.md](dev-docs/firmware.md) |
| Anything touching pins, power or sensors | [docs/wiring.md](docs/wiring.md) |
| Changing what the station sends, or how it's stored | [docs/payload.md](docs/payload.md) |
| Modem / network / Telstra settings | [docs/modem-at-commands.md](docs/modem-at-commands.md) |

## Commands

```bash
# firmware (from firmware/)
pio run                          # build production env "gauge"
pio run -e gauge -e gauge_bench -e at_passthrough   # build everything
# server (from server/)
docker compose config --quiet    # validate compose + .env
./scripts/setup.sh               # secrets, mosquitto passwd/acl (needs docker)
./scripts/test-publish.sh        # end-to-end check with a fake station message
```

On Windows, deep checkout paths break PlatformIO (`Filename too long`, or
missing ArduinoJson headers). Set `PLATFORMIO_WORKSPACE_DIR` to a short path.

## Rules and gotchas

- **Never commit secrets.** `server/.env`, `server/mosquitto/config/passwd`,
  `server/mosquitto/config/acl` and `firmware/include/secrets.h` are
  git-ignored. Only `*.example` templates are committed. The repo is public.
- **3.3 V logic.** SAMD21 pins are not 5 V tolerant. Any 5 V sensor output needs
  a divider or level shifter (see docs/wiring.md, option B).
- **Pins in use:** D5 trig, D6 echo, D7 sensor power (P-MOSFET, active LOW),
  D11/D12 I²C. The board's charger IC (0x6B) is on the same I²C bus. Serial1
  (D13/D14) is free. There's no SoftwareSerial on SAMD.
- **RTC:** `main.cpp` must `rtc.begin(false)` its RTCZero instance. An
  un-begun instance reads a frozen clock. Keep sleeps ≥ 3 s.
- **Don't add Adafruit SleepyDog.** It and RTCZero/ArduinoLowPower both claim
  GCLK2, which breaks the RTC. Use `src/watchdog.cpp` (GCLK5). Any new code
  that can block for more than about 5 minutes must call `watchdogFeed()`.
- **Telstra settings:** `+UMNOPROF` **4** = Telstra (100 is standard Europe;
  confirmed by SparkFun's SARA-R410M driver). `+URAT` 7 = LTE-M, 8 = NB-IoT.
  `+COPS?` AcT 7 = LTE-M; NB-IoT is *expected* to be 9 (unconfirmed on this
  modem). The u-blox PDF in `docs/reference/` is **not** the SARA-R4 manual
  (that's UBX-17003787).
- **Payload changes are a contract** between `firmware/src/uplink.cpp`
  (`buildMessage`), `server/nodered/flows.json` (decode function) and
  `docs/payload.md`. Change all three, and bump `"v"` if it's not
  backwards-compatible.
- **Node-RED flow** is `server/nodered/flows.json`. Keep secrets out of it: the
  function node reads `env.get("INFLUX_TOKEN")` etc. The MQTT broker node uses
  the anonymous *internal* listener, so it has no credentials.
- **Grafana** is provisioned from files (`server/grafana/`). The datasource uid
  is `influxdb-gauge`; the dashboard's Flux queries use the `${bucket}`
  constant variable (default `gauge`).
- **Image tags are pinned** (Watchtower runs on the host). Don't switch them to
  `latest`. A major InfluxDB bump needs a migration.
- **Host ports on the Odroid** are shared with many other stacks. Check
  `ss -ltn` before changing defaults (1883, 1880, 8086, 3300).
- **Not tested yet:** not on hardware, and the Docker stack has never been
  started (only `compose config` and the decode function were run). Don't
  describe behaviour as verified unless you ran it. When something gets
  tested, record it here.

## Git

Single `main` branch. The older repos (weather-station-water-guage-*,
weather-station-dck-shelter) are archived and only point here.
