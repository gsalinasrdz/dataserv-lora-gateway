#!/bin/bash
# DATASERV — Arranque de servicios en WSL2
# Llamado por start_dataserv.ps1

echo "[InfluxDB] Iniciando..."
BOLT_PATH="/home/memowinlinux/dataserv-lora-gateway/influxdb-data/influxd.bolt"
ENGINE_PATH="/home/memowinlinux/dataserv-lora-gateway/influxdb-data/engine"

if [ ! -f "$BOLT_PATH" ]; then
    echo "[InfluxDB] ERROR: bolt no encontrado en $BOLT_PATH"
    echo "           Ejecuta fix_influxdb.sh primero"
else
    sudo pkill -f influxd 2>/dev/null; sleep 2
    sudo nohup influxd \
        --bolt-path="$BOLT_PATH" \
        --engine-path="$ENGINE_PATH" \
        > /var/log/influxdb.log 2>&1 &
    sleep 5
    curl -s http://localhost:8086/health | grep -q '"status":"pass"' \
        && echo "[InfluxDB] OK :8086" \
        || echo "[InfluxDB] ERROR - ver /var/log/influxdb.log"
fi

echo "[Grafana] Iniciando..."
sudo pkill -f grafana-server 2>/dev/null; sleep 2
sudo grafana-server \
    --config=/etc/grafana/grafana.ini \
    --homepath=/usr/share/grafana \
    cfg:default.paths.data=/var/lib/grafana \
    cfg:default.paths.logs=/var/log/grafana \
    cfg:default.paths.plugins=/var/lib/grafana/plugins \
    cfg:default.paths.provisioning=/etc/grafana/provisioning \
    > /var/log/grafana/grafana.log 2>&1 &
sleep 6
curl -s -o /dev/null -w "%{http_code}" http://localhost:3001/api/health | grep -q "200" \
    && echo "[Grafana] OK :3001" \
    || echo "[Grafana] ERROR - ver /var/log/grafana/grafana.log"

echo "[Mosquitto] Iniciando..."
sudo pkill -f mosquitto 2>/dev/null; sleep 1
sudo mosquitto -d -c /etc/mosquitto/mosquitto.conf 2>/dev/null \
    && echo "[Mosquitto] OK :1883" \
    || sudo mosquitto -d && echo "[Mosquitto] OK :1883 (config default)"
