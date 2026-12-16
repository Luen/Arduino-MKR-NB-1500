// USB serial <-> SARA-R410M passthrough, for typing AT commands by hand
// (or connecting u-blox m-center). Build/flash with:
//   pio run -e at_passthrough -t upload && pio device monitor -e at_passthrough
// Type AT commands with CR/LF line endings. See docs/modem-at-commands.md.
#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  SerialSARA.begin(115200);

  pinMode(SARA_RESETN, OUTPUT);
  digitalWrite(SARA_RESETN, LOW);

  // Power-on pulse for the modem.
  pinMode(SARA_PWR_ON, OUTPUT);
  digitalWrite(SARA_PWR_ON, HIGH);
  delay(200);
  digitalWrite(SARA_PWR_ON, LOW);

  while (!Serial) {
  }
  Serial.println("SARA-R410M passthrough ready. Try: AT, ATI9, AT+CSQ, AT+CEREG?");
}

void loop() {
  while (Serial.available()) {
    SerialSARA.write(Serial.read());
  }
  while (SerialSARA.available()) {
    Serial.write(SerialSARA.read());
  }
}
