# Deploying the server on the Odroid

The server is four containers in [`server/docker-compose.yml`](../server/docker-compose.yml):

```
station ──NB-IoT──► internet ──► router :1883 ──► Odroid
                                                    │
                     cc-mosquitto (MQTT, auth on the public listener)
                                                    │  internal listener
                     cc-nodered   (decode JSON → InfluxDB line protocol)
                                                    │
                     cc-influxdb  (InfluxDB 2.7, bucket "gauge")
                                                    │
                     cc-grafana   (dashboard "Crystal Creek bridge")
```

Target host: Odroid-M2, Ubuntu 24.04 aarch64, Docker with the compose plugin,
already running several other stacks plus Watchtower and cloudflared. All
images used here are multi-arch, so arm64 is fine.

## 1. Check the ports are free

Defaults (all changeable in `.env`):

| Port | Service | Exposure |
|---|---|---|
| 1883 | Mosquitto (station listener) | **Forward on the router** |
| 1880 | Node-RED editor | LAN / Tailscale only |
| 8086 | InfluxDB UI / API | LAN / Tailscale only |
| 3300 | Grafana | LAN, or publish via cloudflared |

When this was written, none of these were in use on the Odroid (its other
containers use 2999–8100 and 17777, but not these four). Check again:

```bash
sudo ss -ltnp | grep -E ':(1883|1880|8086|3300)\b' || echo "all free"
```

## 2. Get the code and configure

```bash
cd ~
git clone https://github.com/Luen/Arduino-MKR-NB-1500.git crystal-creek
cd crystal-creek/server
cp .env.example .env
nano .env
```

Set at least:

- `LAN_BIND=192.168.0.101`. This binds Grafana, Node-RED and InfluxDB to the
  LAN address only, like the Odroid's other services.
- `NODE_RED_ADMIN_PASSWORD=...` to put a login on the Node-RED editor.
- Leave the other secrets blank. The next step fills them in.

Then:

```bash
./scripts/setup.sh
```

The script:

- fills blank secrets in `.env` with random values;
- stores a bcrypt hash of the Node-RED password;
- writes `mosquitto/config/passwd` and `mosquitto/config/acl` (both
  git-ignored);
- prints the MQTT user and password to put in `firmware/include/secrets.h`.

It's safe to re-run. It never overwrites a secret that's already set.

## 3. Start it

```bash
docker compose up -d
docker compose ps          # all should be "running" / "healthy" within a minute
docker compose logs -f     # Ctrl-C to stop following
```

InfluxDB sets up the org, bucket, admin user and API token on its **first**
start from `.env`. If you change `INFLUX_*` values later, they won't apply
to the existing database. Change them in the InfluxDB UI, or `docker compose
down -v` to start over (this **deletes all data**).

## 4. Test the pipeline (no station needed)

```bash
./scripts/test-publish.sh
```

This publishes a fake two-reading message through the **authenticated**
listener, exactly as the station does. Then check:

- Node-RED (http://192.168.0.101:1880): the decode node shows a green
  "test-station: 2 readings" status.
- Grafana (http://192.168.0.101:3300): pick `test-station` in the Station
  dropdown.

To delete the test data afterwards:

```bash
docker exec cc-influxdb influx delete --org crystal-creek --bucket gauge \
  --start 1970-01-01T00:00:00Z --stop 2100-01-01T00:00:00Z \
  --predicate 'station="test-station"' --token "$(grep ^INFLUX_TOKEN= .env | cut -d"'" -f2)"
```

## 5. Let the station reach the broker

The station is on Telstra's network, so it reaches your home over the public
internet. That needs one inbound TCP port.

**a. Check you have a public IPv4.** Compare the router's WAN IP with
`curl -4 ifconfig.me`. If they differ, or the WAN IP is in 100.64.0.0/10,
you're behind carrier-grade NAT and inbound ports won't work. Most NBN ISPs
will give you a public IP on request, sometimes for free.

**b. Forward the port.** On the router, forward TCP `1883` (or an unusual
external port such as 18830, which gets fewer scans) to
`192.168.0.101:1883`. Forward **only** this port.

**c. Give it a stable name.** The firmware connects to a hostname
(`SECRET_MQTT_HOST`). If your home IP changes, use the optional DDNS
container. It keeps a Cloudflare DNS record (DNS-only, grey cloud) pointed at
your IP:

```bash
# in .env: CLOUDFLARE_API_TOKEN=... (Zone → DNS → Edit), DDNS_HOSTNAME=gauge.example.com
docker compose --profile ddns up -d
```

**Why not the existing cloudflared tunnel?** Cloudflare Tunnel publishes
HTTP(S) to the world. Raw TCP such as MQTT needs `cloudflared` running on the
*client* too, which the modem can't do. The tunnel is still the right way to
publish **Grafana** (step 7).

**d. Test from outside** (e.g. phone hotspot, or any machine off your LAN):

```bash
./scripts/test-publish.sh gauge.example.com 18830
```

**If you can't get a public IP:** rent a small VPS, run Mosquitto on it as
the station's broker, and add a Mosquitto *bridge* from the Odroid to it. The
bridge connects outbound, so no inbound port is needed at home. That isn't
built here yet.

### Security notes

- The public listener (container port 1884) needs a username and password.
  Its ACL only lets the station **publish** to
  `<root>/<station>/telemetry|status`. It can't subscribe, so it can't read
  anything. The no-password listener (1883 inside the container) isn't
  published to the host.
- MQTT here is **plain TCP**: the password and readings cross the internet
  unencrypted. The worst a sniffed password allows is posting fake readings,
  and the data is public weather and creek levels. TLS (Mosquitto on 8883 with
  a Let's Encrypt cert, plus `NBSSLClient` on the station) is possible
  hardening, at the cost of about 5 kB of TLS handshake per upload over
  NB-IoT. It's not done yet.
- Rotate the station password: clear `MQTT_STATION_PASSWORD` in `.env`, re-run
  `setup.sh`, `docker compose restart mosquitto`, then reflash the station.

## 6. Watchtower

Watchtower on this host updates running containers whose image tag has a
newer build. The tags here are pinned to a minor version
(`eclipse-mosquitto:2.0`, `influxdb:2.7`, `nodered/node-red:4.0`,
`grafana/grafana-oss:11.4.0`). So Watchtower only picks up patch rebuilds,
never a major upgrade like InfluxDB 2 → 3, which would need a data migration.
To freeze a service completely, add this to it in `docker-compose.yml`:

```yaml
    labels:
      - com.centurylinklabs.watchtower.enable=false
```

## 7. Optional: public dashboard through cloudflared

The Odroid already runs a `cloudflared` tunnel. In Cloudflare Zero Trust →
Tunnels → your tunnel → Public Hostname, add e.g. `creek.example.com` →
`http://192.168.0.101:3300`. Then in `.env`:

```
GRAFANA_ROOT_URL=https://creek.example.com
GRAFANA_ANONYMOUS=true      # read-only view without logging in
```

and `docker compose up -d grafana`.

## 8. Backups

```bash
./scripts/backup.sh       # → server/backups/<timestamp>/ (keeps the last 14)
```

This backs up InfluxDB (native `influx backup`), Grafana's database, the
Node-RED folder and `.env`. To run it nightly:

```bash
crontab -e
15 3 * * * cd /home/luen/crystal-creek/server && ./scripts/backup.sh >/dev/null 2>&1
```

Copy `backups/` somewhere off the Odroid now and then. To restore InfluxDB:
`docker cp <backup>/influxdb cc-influxdb:/tmp/r && docker exec cc-influxdb influx restore /tmp/r --full --token ...`.

## 9. Updating

```bash
cd ~/crystal-creek && git pull
cd server && docker compose up -d
```

If you edit the Node-RED flow in the browser, the change is saved to
`server/nodered/flows.json` in the checkout. Commit it so it isn't lost on
the next pull. The Grafana dashboard is provisioned read-only from
`server/grafana/dashboards/crystal-creek.json`. To change it, edit a copy in
the UI, export the JSON, and replace that file.

## Troubleshooting

| Symptom | Look at |
|---|---|
| Station never shows up | `docker compose logs mosquitto`. Do you see `New connection from <Telstra IP>`? If not, it's the router forward, DNS or the station's signal. Check `not authorised` against secrets.h |
| Mosquitto restarting | `docker compose logs mosquitto`. Usually a missing `passwd`/`acl` (run `setup.sh`) or a file permission problem |
| Messages arrive, no data in Grafana | Node-RED debug sidebar ("write errors"); the decode node's status; is the topic root the same in `.env` and secrets.h? |
| Grafana "no data" for water level | Set `GAUGE_ZERO_DISTANCE_MM` in `.env`, then `docker compose up -d nodered`. Only new readings get `water_level_m` |
| Watch live traffic | `docker exec cc-mosquitto mosquitto_sub -t '#' -v` (internal listener) |
| Node-RED can't save flows | `sudo chown -R 1000:1000 server/nodered` |
