# SARA-R410M modem: setup and AT commands (Telstra)

The MKR NB 1500's modem is a u-blox **SARA-R410M-02B** (LTE Cat-M1 + NB-IoT).
The gauge firmware sets the operator profile and radio technology itself on
first boot (`modemProvision()` in `firmware/src/uplink.cpp`). These notes are
for poking at the modem by hand when something won't connect.

## Talking to the modem

Flash the passthrough tool and open a serial monitor:

```bash
cd firmware
pio run -e at_passthrough -t upload
pio device monitor -e at_passthrough     # 115200, send CR+LF
```

The Arduino-IDE sketch `examples/arduino-ide/SerialSARAPassthrough` does the
same thing. u-blox's **m-center** tool can also attach to the board's COM port
once a passthrough is running (it's USB CDC, so the baud rate setting doesn't
matter).

## First-time setup

The firmware does steps 1–2 automatically. They're listed so you know what
it's doing.

1. **MNO profile → Telstra (4).** Deregister, set the profile, reboot the modem:
   ```
   AT+COPS=2
   AT+UMNOPROF=4
   AT+CFUN=15
   ```
   Check it with `AT+UMNOPROF?`, which should reply `+UMNOPROF: 4`.

   > The old README here said `100` is Telstra. **100 is "standard Europe"**;
   > Telstra is **4**. Sources: SparkFun's driver for this exact modem
   > (SARA-R410M-02B, `MNO_TELSTRA = 4` in the SparkFun LTE Shield library),
   > and the `+UMNOPROF` table in the u-blox PDF in `docs/reference/`. To list
   > what your module's firmware supports, use `AT+UMNOPROF=?`.

2. **Radio access technology (RAT).**
   ```
   AT+COPS=2
   AT+URAT=8,7       (8 = NB-IoT, 7 = LTE Cat-M1; the first one listed is preferred)
   AT+CFUN=15
   ```
   Options: `7` Cat-M1 only, `8` NB-IoT only, `7,8` Cat-M1 first, `8,7` NB-IoT
   first. The firmware default is `8,7` (set by `MODEM_RAT` in
   `firmware/include/config.h`). Picking a single technology makes
   registration faster. Telstra's Cat-M1 coverage is wide too, so if NB-IoT is
   flaky at the bridge, try `7,8`.

3. **APN.** Set by the firmware from `SECRET_APN` (in `AT+CGDCONT=1,"IP","<apn>"`).
   `telstra.internet` is Telstra's general data APN. Some IoT/M2M plans
   use a different one (e.g. `telstra.iot`), so use whatever your SIM's plan
   specifies. The old sketches used `telstra.internet`; the old README said
   `telstra.iot`.

Registration can take a couple of minutes the first time, and after any
change.

## Checking the connection

| Command | Good reply | Meaning |
|---|---|---|
| `AT+CPIN?` | `+CPIN: READY` | SIM detected and unlocked |
| `AT+CEREG?` | `+CEREG: 0,1` or `0,5` | Registered (home / roaming). `0,2` = searching, `0,0` = not searching, `0,3` = denied |
| `AT+COPS?` | `+COPS: 0,0,"Telstra",7` | Operator and access technology. **7 = LTE Cat-M1.** NB-IoT should report **9** (E-UTRAN NB-S1 in 3GPP TS 27.007, where 8 is EC-GSM-IoT). The old README said 8. *Not confirmed against the SARA-R4 manual*: note what yours shows when it's on NB-IoT |
| `AT+CSQ` | `+CSQ: 10..31,99` | Signal. dBm ≈ −113 + 2 × first number. Below about 10 is poor. `99,99` = no signal or not registered |
| `AT+CESQ` | | Extended signal quality, including RSRP/RSRQ |
| `AT+CGDCONT?` | your APN | PDP context |
| `AT+CCLK?` | `+CCLK: "26/12/17,08:01:53+40"` | Network time. The `+40` is in quarter-hours, so +10:00 |
| `ATI9` | firmware version | Modem firmware |
| `AT+CLAC` | | Lists every supported command |

Other useful commands:

- `AT+COPS=0`: automatic operator selection.
- `AT+COPS=1,2,"50501"`: force Telstra (MCC 505, MNC 01).
- `AT+COPS=2`: deregister.
- `AT+CFUN=15`: reboot the modem (applies profile and RAT changes).
- `AT+UPSV?`: UART power saving (`0` = off).
- `AT+CCLK="26/12/17,08:01:53+40"`: set the clock by hand.

## Coverage at the bridge

Check Telstra's coverage map for **NB-IoT** and **LTE-M** (they're separate
layers) at the site. Then confirm on site before installing: run
`gauge_bench` there with a laptop, or flash `examples/arduino-ide/NBScanNetworks`.
Phones don't show NB-IoT signal, so a phone's bars don't tell you much.

## Reference documents

- [`reference/Telstra-Arduino-MKR-NB-1500-Starter-Guide.pdf`](reference/Telstra-Arduino-MKR-NB-1500-Starter-Guide.pdf):
  Telstra's kit guide. It covers installing the MKRNB library, fitting the
  antenna and SIM, running `ChooseRadioAccessTechnology` (option 2 = Cat-M1
  preferred, NB-IoT fallback), and testing with `NBWebClient`.
- [`reference/u-blox-CEL_ATCommands_UBX-13002752_R65.pdf`](reference/u-blox-CEL_ATCommands_UBX-13002752_R65.pdf):
  **Not the right manual for this modem.** It's u-blox's general AT manual
  (R65, Jan 2019) for the LARA-R2, LISA, LEON and TOBY families. It doesn't
  cover the SARA-R4 or commands like `+CPSMS`. It's kept for the standard
  3GPP commands (`+CEREG`, `+CSQ`, `+COPS`, `+CCLK`), which work the same.
  For the SARA-R410M use u-blox's *SARA-R4 series AT commands manual*
  (document UBX-17003787), from u-blox's SARA-R4 product page.
- [Digital Matter: suggested 4G settings for Australia](https://support.digitalmatter.com/en_US/lte-mnb-iot/australia-suggested-4g-settings)
- [Telstra's MKR NB 1500 + Mosquitto example](https://github.com/telstra/arduino-mkr-nb-1500-mosquitto)
- [MKRNB library](https://github.com/arduino-libraries/MKRNB)
