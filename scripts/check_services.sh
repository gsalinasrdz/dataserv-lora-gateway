#!/bin/bash
echo "=== SERVICIOS DATASERV ==="

# InfluxDB
if ps aux | grep influxd | grep -v grep > /dev/null; then
    echo "InfluxDB:    RUNNING :8086"
else
    echo "InfluxDB:    STOPPED"
fi

# MQTT
if ps aux | grep mosquitto | grep -v grep > /dev/null; then
    echo "MQTT:        RUNNING :1883"
else
    echo "MQTT:        STOPPED"
fi

# Node.js gateway
if ps aux | grep 'node.*index' | grep -v grep > /dev/null; then
    echo "Node.js GW:  RUNNING :3000"
else
    echo "Node.js GW:  STOPPED"
fi

# Chronograf
if ps aux | grep chronograf | grep -v grep > /dev/null; then
    echo "Chronograf:  RUNNING :8888"
else
    echo "Chronograf:  STOPPED"
fi

# Grafana
if ps aux | grep grafana | grep -v grep > /dev/null; then
    echo "Grafana:     RUNNING :3001"
else
    echo "Grafana:     STOPPED"
fi

echo ""
echo "=== INFLUXDB TOKEN ==="
cat /home/memowinlinux/dataserv-lora-gateway/.env 2>/dev/null | grep INFLUX_TOKEN || \
cat /root/dataserv-lora-gateway/.env 2>/dev/null | grep INFLUX_TOKEN || \
find /home -name ".env" 2>/dev/null | xargs grep INFLUX_TOKEN 2>/dev/null | head -1 || \
echo "Token no encontrado en .env"

echo ""
echo "=== INFLUXDB HEALTH ==="
python3 -c "
import urllib.request
try:
    r = urllib.request.urlopen('http://localhost:8086/health')
    print(r.read().decode()[:100])
except Exception as e:
    print('ERROR: ' + str(e))
"
