#!/usr/bin/env bash
# Publish a fake station message through the *authenticated* listener, exactly
# as the station would, so you can check the whole pipeline end to end:
#   ./scripts/test-publish.sh            # against this machine
#   ./scripts/test-publish.sh my.host 1883   # against the public address
set -euo pipefail
cd "$(dirname "$0")/.."

get() { grep -E "^$1=" .env | head -n1 | cut -d= -f2- | sed -e "s/^'//" -e "s/'$//"; }
host=${1:-localhost}
port=${2:-$(get MQTT_DEVICE_PORT)}
port=${port:-1883}
user=$(get MQTT_STATION_USER); user=${user:-station}
root=$(get MQTT_TOPIC_ROOT); root=${root:-crystalcreek}
station=${STATION_ID:-test-station}
now=$(date +%s)

payload=$(cat <<JSON
{"v":1,"id":"$station","fw":"test","up":3600,"rst":64,"buf":2,"csq":17,"rat":9,
 "r":[{"a":900,"ts":$((now-900)),"d":2412,"t":24.31,"h":81.5,"p":1009.42,"b":3.98},
      {"a":0,"ts":$now,"d":2398,"t":24.12,"h":82.1,"p":1009.38,"b":3.97}]}
JSON
)

docker run --rm --network host eclipse-mosquitto:2.0 mosquitto_pub \
  -h "$host" -p "$port" -u "$user" -P "$(get MQTT_STATION_PASSWORD)" \
  -q 1 -t "$root/$station/telemetry" -m "$payload"
echo "Published to $root/$station/telemetry on $host:$port"
echo "Check: Grafana dashboard, or"
echo "  docker exec cc-influxdb influx query 'from(bucket:\"$(get INFLUX_BUCKET)\") |> range(start:-1h) |> filter(fn:(r)=>r.station==\"$station\")' --org $(get INFLUX_ORG) --token \$INFLUX_TOKEN"
