#!/usr/bin/env bash
# Back up InfluxDB (native backup), Grafana's DB and Node-RED's folder into
# ./backups/<timestamp>/. Run from cron, e.g. daily:
#   15 3 * * * cd /home/luen/crystal-creek/server && ./scripts/backup.sh >/dev/null
set -euo pipefail
cd "$(dirname "$0")/.."

get() { grep -E "^$1=" .env | head -n1 | cut -d= -f2- | sed -e "s/^'//" -e "s/'$//"; }
stamp=$(date +%Y%m%d-%H%M%S)
dest="backups/$stamp"
mkdir -p "$dest"

docker exec cc-influxdb rm -rf /tmp/backup
docker exec cc-influxdb influx backup /tmp/backup --token "$(get INFLUX_TOKEN)" >/dev/null
docker cp cc-influxdb:/tmp/backup "$dest/influxdb"
docker exec cc-influxdb rm -rf /tmp/backup

docker cp cc-grafana:/var/lib/grafana/grafana.db "$dest/grafana.db"
tar -czf "$dest/nodered.tgz" --exclude=node_modules nodered
cp .env "$dest/env" && chmod 600 "$dest/env"

# keep the last 14 backups
ls -1d backups/*/ | sort | head -n -14 | xargs -r rm -rf
echo "Backup written to $dest"
