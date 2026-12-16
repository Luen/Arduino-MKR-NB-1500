#include "uplink.h"

#include <ArduinoJson.h>
#include <ArduinoMqttClient.h>
#include <MKRNB.h>

#include "config.h"
#include "log.h"
#include "secrets_or_example.h"
#include "watchdog.h"

namespace {
NB nbAccess;
GPRS gprs;
NBClient net;
MqttClient mqtt(net);
NBScanner scanner;

// 2024-01-01T00:00:00Z. Anything earlier from AT+CCLK means "not set".
constexpr uint32_t kSaneEpoch = 1704067200UL;
constexpr size_t kPayloadMax = 1536;
char payload[kPayloadMax];

// Sends `cmd`, returns the text after "<prefix>: " in the reply, or "".
String query(const char *cmd, const char *prefix, unsigned long timeoutMs = 2000) {
  String resp;
  MODEM.send(cmd);
  if (MODEM.waitForResponse(timeoutMs, &resp) != 1) {
    return "";
  }
  const int at = resp.indexOf(prefix);
  if (at < 0) {
    return "";
  }
  String value = resp.substring(at + strlen(prefix));
  value.trim();
  if (value.startsWith(":")) {
    value.remove(0, 1);
  }
  value.trim();
  return value;
}

bool command(const char *cmd, unsigned long timeoutMs = 5000) {
  MODEM.send(cmd);
  return MODEM.waitForResponse(timeoutMs) == 1;
}

float round2(float v) { return roundf(v * 100.0f) / 100.0f; }

size_t buildMessage(const Reading *readings, size_t n, uint32_t nowRtc,
                    const DeviceInfo &info, size_t buffered, int64_t utcOffset,
                    const UplinkStatus &status) {
  JsonDocument doc;
  doc["v"] = 1;
  doc["id"] = STATION_ID;
  doc["fw"] = FIRMWARE_VERSION;
  doc["up"] = info.uptimeS;
  doc["rst"] = info.resetCause;
  doc["buf"] = buffered;
  if (status.signalCsq != 99) {
    doc["csq"] = status.signalCsq;
  }
  if (status.accessTech >= 0) {
    doc["rat"] = status.accessTech;
  }
  JsonArray arr = doc["r"].to<JsonArray>();
  for (size_t i = 0; i < n; i++) {
    const Reading &r = readings[i];
    JsonObject o = arr.add<JsonObject>();
    o["a"] = nowRtc - r.rtcSeconds; // age in seconds at send time
    if (utcOffset != 0) {
      o["ts"] = (uint32_t)((int64_t)r.rtcSeconds + utcOffset);
    }
    if (r.distanceMm != kNoInt16) o["d"] = r.distanceMm;
    if (r.tempCentiC != kNoInt16) o["t"] = r.tempCentiC / 100.0f;
    if (r.humidityCenti != kNoUint16) o["h"] = r.humidityCenti / 100.0f;
    if (r.pressurePa != 0) o["p"] = round2(r.pressurePa / 100.0f);
    o["b"] = r.batteryMv / 1000.0f;
  }
  const size_t len = serializeJson(doc, payload, kPayloadMax);
  if (doc.overflowed() || len >= kPayloadMax - 1) {
    return 0;
  }
  return len;
}
} // namespace

void modemOff() {
  // AT+CPWROFF, falling back to the power pin if the modem doesn't answer.
  MODEM.shutdown();
  MODEM.end();
}

void modemProvision() {
  watchdogFeed();
  if (!MODEM.begin(true)) {
    LOGLN("modem: no response at power-on");
    modemOff();
    return;
  }
  // Two passes: changing the MNO profile can reset the RAT selection.
  for (int pass = 0; pass < 2; pass++) {
    watchdogFeed();
    bool changed = false;

    const String mno = query("AT+UMNOPROF?", "+UMNOPROF");
    LOGF("modem: MNO profile %s (want %d)\n", mno.c_str(), MODEM_MNO_PROFILE);
    if (mno.length() && mno.toInt() != MODEM_MNO_PROFILE) {
      command("AT+COPS=2", 30000); // must deregister first
      char cmd[32];
      snprintf(cmd, sizeof cmd, "AT+UMNOPROF=%d", MODEM_MNO_PROFILE);
      changed = command(cmd) || changed;
    }

    String rat = query("AT+URAT?", "+URAT");
    rat.replace(" ", "");
    LOGF("modem: RAT %s (want %s)\n", rat.c_str(), MODEM_RAT);
    if (rat.length() && rat != MODEM_RAT) {
      command("AT+COPS=2", 30000);
      changed = command("AT+URAT=" MODEM_RAT) || changed;
    }

    if (!changed) {
      break;
    }
    LOGLN("modem: settings changed, rebooting modem");
    command("AT+CFUN=15", 10000);
    delay(5000);
    watchdogFeed();
    MODEM.autosense(30000);
  }
  modemOff();
}

size_t uplinkSend(const Reading *readings, size_t count, uint32_t (*rtcNow)(),
                  const DeviceInfo &info, int64_t &utcOffset,
                  UplinkStatus &status) {
  size_t sent = 0;
  const uint32_t started = millis();
  watchdogFeed();

  nbAccess.setTimeout(NETWORK_ATTACH_TIMEOUT_MS);
  gprs.setTimeout(60000);
  LOGLN("modem: attaching");
  if (nbAccess.begin(SECRET_SIM_PIN, SECRET_APN, SECRET_APN_USER, SECRET_APN_PASS,
                     true, true) != NB_READY) {
    LOGLN("modem: network registration failed");
    modemOff();
    return 0;
  }
  watchdogFeed();
  if (gprs.attachGPRS() != GPRS_READY) {
    LOGLN("modem: data attach failed");
    modemOff();
    return 0;
  }
  watchdogFeed();
  LOGF("modem: attached in %lus\n", (unsigned long)((millis() - started) / 1000));

  const String csq = scanner.getSignalStrength();
  status.signalCsq = csq.length() ? csq.toInt() : 99;
  const String cops = query("AT+COPS?", "+COPS");
  const int lastComma = cops.lastIndexOf(',');
  status.accessTech = lastComma >= 0 ? cops.substring(lastComma + 1).toInt() : -1;
  LOGF("modem: CSQ %d, COPS %s\n", status.signalCsq, cops.c_str());

  // Network time (UTC). Only trust it if it looks like a real date. Read the
  // RTC at the same moment, so the offset isn't skewed by the attach time.
  // Keep the existing offset unless it has drifted by more than 2 s, so a
  // re-sent reading gets exactly the same timestamp (InfluxDB overwrites it).
  const unsigned long utc = nbAccess.getTime();
  const uint32_t rtcAtUtc = rtcNow();
  if (utc >= kSaneEpoch) {
    const int64_t offset = (int64_t)utc - (int64_t)rtcAtUtc;
    const int64_t drift = offset - utcOffset;
    if (utcOffset == 0 || drift > 2 || drift < -2) {
      utcOffset = offset;
    }
    LOGF("time: network UTC %lu\n", utc);
  }

  mqtt.setId(STATION_ID);
  mqtt.setUsernamePassword(SECRET_MQTT_USER, SECRET_MQTT_PASS);
  mqtt.setCleanSession(true);
  mqtt.setKeepAliveInterval(120 * 1000L);
  mqtt.setConnectionTimeout(30 * 1000L);

  if (!mqtt.connect(SECRET_MQTT_HOST, SECRET_MQTT_PORT)) {
    LOGF("mqtt: connect failed (%d)\n", mqtt.connectError());
    modemOff();
    return 0;
  }
  watchdogFeed();

  const char *topic = MQTT_TOPIC_ROOT "/" STATION_ID "/telemetry";
  while (sent < count) {
    size_t n = count - sent;
    if (n > READINGS_PER_MESSAGE) n = READINGS_PER_MESSAGE;
    const uint32_t nowRtc = rtcNow(); // ages are relative to publish time
    size_t len = buildMessage(readings + sent, n, nowRtc, info,
                              info.buffered - sent, utcOffset, status);
    while (len == 0 && n > 1) { // too big: try fewer readings
      n /= 2;
      len = buildMessage(readings + sent, n, nowRtc, info,
                         info.buffered - sent, utcOffset, status);
    }
    if (len == 0) break;

    // QoS 1: endMessage() waits for the broker's PUBACK, so a reading only
    // leaves the device buffer once the broker has it.
    mqtt.beginMessage(topic, (unsigned long)len, false, 1);
    mqtt.write((const uint8_t *)payload, len);
    if (mqtt.endMessage() != 1) {
      LOGLN("mqtt: publish not acknowledged");
      break;
    }
    sent += n;
    LOGF("mqtt: published %u readings (%u bytes)\n", (unsigned)n, (unsigned)len);
    watchdogFeed();
  }

  mqtt.stop();
  modemOff();
  LOGF("uplink: %u/%u sent, radio on %lus\n", (unsigned)sent, (unsigned)count,
       (unsigned long)((millis() - started) / 1000));
  return sent;
}
