#!/bin/bash
echo "=== InfluxDB Token Sources ==="

# 1. Del archivo .env
echo "--- .env files ---"
find /home /root -name ".env" 2>/dev/null | while read f; do
    echo "[$f]"
    grep -i "influx\|token" "$f" 2>/dev/null || echo "  (no influx entries)"
done

# 2. Del CLI de influx
echo ""
echo "--- influx auth list ---"
influx auth list 2>/dev/null || echo "influx CLI no disponible o requiere token"

# 3. Del archivo de configuracion de influx CLI
echo ""
echo "--- influx CLI config ---"
cat /home/memowinlinux/.influxdbv2/configs 2>/dev/null || \
cat /root/.influxdbv2/configs 2>/dev/null || \
find /home /root -name "configs" -path "*influxdb*" 2>/dev/null | xargs cat 2>/dev/null || \
echo "No configs encontrados"

# 4. Del bolt DB (token de admin inicial)
echo ""
echo "--- InfluxDB bolt path ---"
find /var /home /root -name "influxd.bolt" 2>/dev/null | head -3

# 5. Variables de entorno
echo ""
echo "--- ENV vars ---"
env | grep -i "influx\|token" | grep -v "PATH" || echo "Ninguna"
