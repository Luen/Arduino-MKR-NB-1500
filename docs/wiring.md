# Wiring the station

This covers the bridge station: MKR NB 1500, BME280 weather sensor, waterproof
ultrasonic water-level sensor, LiPo battery and a small solar panel.

> **Status: not built or tested yet.** Where the facts come from:
>
> - **Pin map:** the board's own definition files in the Arduino SAMD core
>   (`variants/mkrnb1500`).
> - **Board specs:** Arduino's published tech specs (`tech-specs.yml` in
>   arduino/docs-content): 3.3 V I/O, 7 mA per I/O pin, 5–7 V nominal input,
>   single-cell LiPo ≥ 1500 mAh on JST PH, NB-IoT draw 60–140 mA.
> - **Sensor, CN3065 and MOSFET ratings:** typical datasheet and listing
>   values. **Check them against the exact parts you have.**
>
> Check each connection with a multimeter before you plug in the battery, and
> bench-test everything (`pio run -e gauge_bench`) before it goes on the
> bridge.

## Parts

**Bought** = in the AliExpress orders for this project. **Assumed** = not in
the order list; the old sketches were written for it, so confirm what you
actually have. **To buy** = needed and not in the orders.

| Part | Qty | Status | Used for |
|---|---|---|---|
| Arduino MKR NB 1500 + u.FL antenna | 1 | Have | Controller + Telstra NB-IoT / LTE-M modem |
| Telstra SIM (micro-SIM) | 1 | Have | Data plan with NB-IoT/LTE-M enabled |
| BME280 module, **3.3 V** version | 5 | Bought | Air temperature, humidity, pressure |
| Waterproof ultrasonic sensor: JSN-SR04T **v3.0** or AJ-SR04M | 1 | **Assumed** | Distance from sensor down to water |
| 3 W 5 V polycrystalline solar panel | 2 | Bought | Charging (one is plenty) |
| CN3065 solar LiPo charger board | 5 | Bought | Solar → LiPo charging |
| JST-PH 2.0 2-pin leads | 10 pairs | Bought | Battery and panel connections |
| M12×1.5 IP68 breather vent | 1 | Bought | Stops the enclosure "breathing" water in |
| TXS0102 / TXS0108E level shifters | 2 / 1 | Bought | Only for the 5 V sensor option (B) |
| TMP102 temperature breakout | 1 | Bought | Optional, not used by the firmware yet |
| mini560 3.3 V buck | 1 | Bought | Not needed in this design |
| 10 W 5 V USB-C panels, 1.25 mm micro-JST leads, extra BME280s | | Bought | Other projects (spares here) |
| **Single-cell LiPo, 3.7 V, ≥ 1500 mAh** (2000–5000 mAh suggested) with JST-PH 2.0 | 1 | **To buy** | Arduino specifies a 1500 mAh minimum for this board because the modem's current peaks are more than USB alone can supply |
| P-channel logic-level MOSFET: AO3401A or IRLML6402 (SOT-23, on a breakout); must switch fully at −3.3 V V<sub>GS</sub> | 1 | **To buy** | Switches the ultrasonic sensor off between readings |
| 100 kΩ, 1 kΩ resistors; 47 µF capacitor | 1 each | **To buy** | MOSFET gate pull-up and series resistor; sensor supply decoupling |
| 1N5819 Schottky diode | 1 | **To buy** | Stops the battery leaking back into the panel at night |
| IP65+ polycarbonate enclosure, cable glands | 1 | **To buy** | Electronics box. Use a non-metal box so the antenna works |
| Radiation shield (Stevenson screen) for the BME280 | 1 | **To buy** or make | Stops sun on the box reading as air temperature |
| Conformal coating (e.g. Jaycar NA1002) | 1 | **To buy** | Protects the boards from humidity |

## Pin map

From `variants/mkrnb1500/variant.h` in the Arduino SAMD core, plus
`firmware/include/config.h`.

| MKR pin | Connects to | Notes |
|---|---|---|
| **VCC** (3.3 V out) | BME280 VIN; MOSFET source | The MKR's 3.3 V rail. Not 5 V. |
| **GND** | Every ground | One common ground |
| **D11 / SDA** | BME280 SDA | I²C. The board's charger chip (BQ24195L, 0x6B) shares this bus; no address clash |
| **D12 / SCL** | BME280 SCL | I²C |
| **D5** | Ultrasonic TRIG | `PIN_US_TRIG` |
| **D6** | Ultrasonic ECHO | `PIN_US_ECHO`. **3.3 V max**, see below |
| **D7** | MOSFET gate (through 1 kΩ) | `PIN_SENSOR_POWER`. LOW = sensor on |
| JST battery socket | LiPo (+ CN3065 BAT output) | Check the polarity |
| internal `ADC_BATTERY` | (on-board divider) | Battery voltage. Nothing to wire |

> ⚠️ **The SAMD21 is a 3.3 V chip and its pins are not 5 V tolerant.** Never
> put a 5 V signal straight onto a pin. The old sketches used pins 10/11 for
> SoftwareSerial. That doesn't exist on this board, and pin 11 is SDA.

## Diagram

Power:

```
 3 W 5 V panel (+) ──►|── 1N5819 ──► CN3065 IN+        CN3065 BAT+ ──┬──► LiPo (+) ──► MKR battery JST (+)
 3 W 5 V panel (−) ─────────────────► CN3065 IN−        CN3065 BAT− ──┴──► LiPo (−) ──► MKR battery JST (−)
```

Sensors (all grounds common with MKR GND):

```
 MKR VCC (3.3 V) ──┬──────────────────────────────► BME280 VIN
                   │                                BME280 GND ── GND
                   │                                BME280 SDA ── D11/SDA
                   │                                BME280 SCL ── D12/SCL
                   │                                BME280 SDO ── GND   (address 0x76)
                   │
                   ├── 100 kΩ ──┐
                   │            │
                source        gate ── 1 kΩ ── D7     (D7 LOW = sensor on)
               [ P-MOSFET  AO3401A / IRLML6402 ]
                 drain
                   │
                   ├── 47 µF ── GND
                   └──────────────────────────────► Ultrasonic VCC
                                                    Ultrasonic TRIG ◄── D5
                                                    Ultrasonic ECHO ──► D6  (3.3 V sensor only, see option B)
                                                    Ultrasonic GND  ── GND
```

## Step by step

### 1. Battery and solar (do this last, and check polarity first)

1. **Check the JST polarity.** AliExpress JST-PH leads are often wired the
   opposite way to Arduino's socket. With a multimeter, confirm the battery's
   + goes to the socket pin marked **+** on the MKR silkscreen. A reversed
   LiPo can destroy the charger chip.
2. Panel → **1N5819 Schottky** (banded end towards the charger) → CN3065
   **IN+**. Panel − → **IN−**.
3. CN3065 **BAT+ / BAT−** → LiPo + / −. The LiPo also plugs into the MKR's
   battery socket, so the CN3065, the battery and the MKR all share the same
   two wires.
4. **Measure the panel's open-circuit voltage in full sun.** "5 V" panels
   often read 6–7 V with no load. The CN3065 is a 4.4–6 V input part, and the
   diode takes off about 0.3 V. If yours reads much over 6.5 V, add a second
   diode in series or use a different charger.
5. Why not the panel straight into the MKR's VIN pin? Arduino rates the input
   at 5–7 V nominal, and the board has its own charger. But a "5 V" panel's
   open-circuit voltage can approach or pass 7 V on a cold, clear morning.
   The CN3065 is designed for a solar input that sags. If you'd rather use VIN,
   measure the panel first and add a protection diode.

Why the CN3065 and not the MKR's own charger: it's built for a solar panel's
sagging input. The MKR's charger expects a steady 5 V USB-style supply. With
USB plugged in for debugging, both chargers top up the same cell. That's fine
for a bench session. In the field only the CN3065 charges.

**Heat:** LiPos shouldn't be charged above about 45 °C. Under the bridge deck
is shade. Put the box there and run the panel cable out to the sun, rather
than putting the battery box in direct sun.

### 2. BME280 (3.3 V module)

| BME280 | MKR |
|---|---|
| VIN / VCC | VCC (3.3 V) |
| GND | GND |
| SCL | D12 / SCL |
| SDA | D11 / SDA |
| CSB | leave open (pulled up on the module = I²C mode) |
| SDO | GND → address **0x76** (firmware default). To 3.3 V → 0x77; then set `BME280_I2C_ADDRESS` |

- Mount it outside the electronics box, in a radiation shield, on a short
  (< 1 m) cable through a gland. Inside a sunny box it reads the box, not the
  air.
- The firmware runs it in forced mode, so it sleeps between readings (< 1 µA).
  It doesn't need power switching.

### 3. Ultrasonic sensor

**Option A (recommended): 3.3 V sensor, no level shifting.** The JSN-SR04T
**v3.0** and the AJ-SR04M are both rated 3.0–5.5 V. At 3.3 V the echo pin
comes back at 3.3 V, so it goes straight into D6. Leave the sensor in its
factory **trigger/echo** mode (don't fit any mode-select resistor).

| Sensor | Connect to |
|---|---|
| VCC / 5V | MOSFET **drain**, plus 47 µF to GND near the sensor |
| Trig | D5 |
| Echo | D6 |
| GND | GND |

**MOSFET switch** (P-channel, high side): **source** to MKR VCC (3.3 V),
**drain** to sensor VCC, **gate** to D7 through 1 kΩ, plus 100 kΩ from gate to
source. The pull-up holds the sensor off while the MCU sleeps or resets. These
sensors draw about 5–8 mA even when idle, which on its own would be over
150 mAh a day. If you skip the MOSFET, wire the sensor VCC to MKR VCC and
build with `-DPIN_SENSOR_POWER=-1`.

**Option B: older 5 V-only sensor (e.g. JSN-SR04T v2).** You need a 5 V supply,
which you don't get on battery: the MKR's 5 V pin is only live on USB/VIN.
Use a small boost converter, switched by the same MOSFET. Then **level-shift
the echo**:

- a divider: ECHO → 10 kΩ → D6, and D6 → 20 kΩ → GND (5 V becomes 3.3 V), or
- the TXS0102 you have: VCCA = 3.3 V, VCCB = 5 V, OE → VCCA, B1 ← ECHO,
  A1 → D6. TRIG can go direct (3.3 V is a valid high for these sensors) or
  through A2/B2.

**Mounting:**

- Point it straight down at water that stays wet at low flow. Keep it clear of
  piers, railings and snags. These sensors have a wide cone (about 45–75°), and
  anything inside it returns an echo first.
- **Measure deck-to-creek-bed before buying a bracket.** These sensors read
  about 0.25–4.5 m. Readings outside `US_MIN_MM`–`US_MAX_MM` are dropped. If
  the bed is further than about 4.5 m down, low-flow readings will drop out
  (floods will still read). For deeper sites, consider a radar level sensor or
  a submerged pressure transducer.
- Mount everything above the highest flood debris line you can find.
- After install, measure from the sensor face to a known level. Set
  `GAUGE_ZERO_DISTANCE_MM` in `server/.env` so Grafana shows water level, not
  just distance.

The firmware corrects the speed of sound using the BME280 air temperature
(about 0.17 % per °C), and takes the median of 7 pings.

### 4. Antenna and SIM

- Attach the u.FL antenna once and leave it. These connectors wear out after
  a few dozen insertions.
- The micro-SIM goes in the slot under the antenna connector, on the back of
  the board.
- In a plastic box the supplied antenna is fine. In a metal box, or for weak
  signal, use an external LTE antenna (700 MHz band 28 matters for Telstra
  NB-IoT) on a u.FL-to-SMA bulkhead pigtail.

### 5. Enclosure

- IP65 or better, polycarbonate. Use cable glands for the sensor, BME280 and
  panel leads.
- Fit the **M12×1.5 breather vent** low on the box. It lets the box breathe
  through a membrane, so temperature swings don't suck humid air in past the
  seals.
- Add a silica gel sachet. Coat the boards with conformal coating, masking
  the antenna connector, the SIM slot, the USB port and the JST sockets.
- Optional: the MKR's green power LED is always on. Cut its trace or remove
  it to save a little power.

## Power budget (estimate, measure yours)

| State | Current (rough) | Time per hour | mAh per day |
|---|---|---|---|
| Asleep (MCU standby, modem off, sensor off) | ~1–3 mA (board regulator, charger IC, LED) | ~58 min | 25–70 |
| Sampling (BME280 + ultrasonic) | ~30 mA | ~5 s × 4 | ~1 |
| Modem attach + upload (NB-IoT) | 60–140 mA (Arduino's NB1 figure) | 30–90 s | 15–90 |
| **Total** | | | **~40–160 mAh/day** |

A 3 W panel gives roughly 1–1.5 Ah a day in a north-Queensland winter, even
after charger losses and partial shade. So a 3000 mAh LiPo should carry about
2 weeks of heavy cloud, and the firmware stops uploading below
`LOW_BATTERY_V` (3.45 V) to stretch that further. To measure the real numbers,
put a USB power meter or multimeter in series with the battery and watch one
full cycle.

## Before it goes on the bridge

1. Build and flash `gauge_bench`, open the serial monitor, and check each
   sample line: distance, temperature, humidity, pressure, battery.
2. Check the battery reading against a multimeter and adjust
   `BATTERY_FULL_SCALE_V` if needed.
3. Check the Telstra signal at the bridge (see
   [modem-at-commands.md](modem-at-commands.md)). Before trusting it, leave it
   uploading at the site for a day on `gauge_bench`.
4. Flash `gauge` (the production timing), seal the box, and install it.
