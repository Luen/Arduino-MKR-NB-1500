#pragma once
#include <stddef.h>
#include <stdint.h>

#include "sensors.h"

struct UplinkStatus {
  int signalCsq = 99; // AT+CSQ rssi index, 99 = unknown
  int accessTech = -1; // AcT from AT+COPS?: 7 = LTE-M, 9 = NB-IoT
};

// One-time modem setup (MNO profile, radio technology). Both settings are
// stored in the modem's NVM, so this is a no-op after the first boot.
void modemProvision();

// Make sure the modem is powered down (it draws far more than the MCU).
void modemOff();

// Powers the modem up, attaches to the network, connects to MQTT, publishes
// the readings in chunks and powers the modem off again. Returns how many
// readings (from the front of `readings`) were delivered.
//
// `rtcNow` returns the current RTC seconds (monotonic). `utcOffset` is UTC
// epoch minus RTC seconds; it's 0 until the network has given us the time,
// and uplinkSend updates it when it can.
struct DeviceInfo {
  uint32_t uptimeS;    // seconds since boot
  uint8_t resetCause;  // PM->RCAUSE at boot (0x20 = watchdog, 0x40 = reset btn)
  size_t buffered;     // readings waiting on the device, including these
};

size_t uplinkSend(const Reading *readings, size_t count, uint32_t (*rtcNow)(),
                  const DeviceInfo &info, int64_t &utcOffset,
                  UplinkStatus &status);
