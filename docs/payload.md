# Station → server message format

The station publishes JSON over MQTT (QoS 1) to:

```
<MQTT_TOPIC_ROOT>/<STATION_ID>/telemetry        e.g. crystalcreek/crystal-creek-01/telemetry
```

One message carries up to `READINGS_PER_MESSAGE` (12) buffered readings. An
hourly upload is normally one message of 4 readings.

```json
{
  "v": 1,
  "id": "crystal-creek-01",
  "fw": "1.0.0",
  "up": 7260,
  "rst": 64,
  "buf": 4,
  "csq": 17,
  "rat": 9,
  "r": [
    { "a": 2700, "ts": 1797457200, "d": 2412, "t": 24.31, "h": 81.5, "p": 1009.42, "b": 3.98 },
    { "a": 1800, "ts": 1797458100, "d": 2398, "t": 24.12, "h": 82.1, "p": 1009.38, "b": 3.97 }
  ]
}
```

| Key | Meaning |
|---|---|
| `v` | Schema version (1) |
| `id` | Station id. Must match the topic segment, or Node-RED drops the message |
| `fw` | Firmware version |
| `up` | Seconds since the station booted |
| `rst` | SAMD21 reset cause (`PM->RCAUSE`): 0x01 power-on, 0x20 **watchdog**, 0x40 reset button/system |
| `buf` | Readings still on the station, counting this message's |
| `csq` | `AT+CSQ` signal index (dBm ≈ −113 + 2 × csq); omitted if unknown |
| `rat` | Access technology from `AT+COPS?`: 7 = LTE-M, 9 = NB-IoT |
| `r[]` | Readings, oldest first |
| `r.a` | Age in seconds at send time (always present) |
| `r.ts` | UTC epoch seconds, present once the modem has had network time |
| `r.d` | Distance from sensor face to water, mm (omitted if invalid) |
| `r.t` | Air temperature, °C |
| `r.h` | Relative humidity, % |
| `r.p` | Pressure, hPa (station level, not sea level) |
| `r.b` | Battery, volts |

Node-RED (`server/nodered/flows.json`) writes this to InfluxDB as:

- measurement **`gauge`**, tag `station`, fields `distance_mm`,
  `water_level_m` (only if `GAUGE_ZERO_DISTANCE_MM` is set), `air_temp_c`,
  `humidity_pct`, `pressure_hpa`, `battery_v`. Timestamped from `ts`, or from
  receive time minus `a` if `ts` is missing.
- measurement **`gauge_device`**, tag `station`, fields `csq`, `rssi_dbm`,
  `rat`, `uptime_s`, `buffered`, `reset_cause`, `readings`, `fw`, stamped with
  the receive time.

Readings carry the device's UTC timestamp (RTC + an offset learned from the
network clock, updated only when it drifts by more than 2 s). So a re-sent
batch (say, after a lost PUBACK) normally lands on the same timestamps, and
InfluxDB overwrites the points instead of duplicating them. Readings sent
before the station's first network time use `a`, and don't have that property.
