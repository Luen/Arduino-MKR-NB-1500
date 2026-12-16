// Copy this file to secrets.h (git-ignored) and fill it in.
#pragma once

// Short, unique name for this station. Used in the MQTT client id and topic.
#define STATION_ID "crystal-creek-01"

// SIM
#define SECRET_SIM_PIN "" // blank unless the SIM is PIN-locked
// Telstra APN. "telstra.internet" is Telstra's general data APN. IoT/M2M plans
// can use a different one (check the plan's welcome pack or Telstra's portal).
#define SECRET_APN "telstra.internet"
#define SECRET_APN_USER ""
#define SECRET_APN_PASS ""

// MQTT broker as seen from the internet: your home's public IP or a dynamic DNS
// name, and the port forwarded on your router to the Odroid's MQTT_DEVICE_PORT.
#define SECRET_MQTT_HOST "gauge.example.com"
#define SECRET_MQTT_PORT 1883
// Device login created by server/scripts/setup.sh (see dev-docs/deploy.md).
#define SECRET_MQTT_USER "station"
#define SECRET_MQTT_PASS "change-me"
// Topic root. The station publishes to <root>/<STATION_ID>/telemetry.
#define MQTT_TOPIC_ROOT "crystalcreek"
