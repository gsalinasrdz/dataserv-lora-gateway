#!/bin/bash
# DATASERV — Instalación HiveMQ Subscriber en Jetson Nano
# Ejecutar como: bash instalar_jetson.sh

set -e

echo "=== DATASERV: Instalando HiveMQ Subscriber ==="

# 1. Instalar paho-mqtt
echo "[1/4] Instalando paho-mqtt..."
pip3 install paho-mqtt

# 2. Copiar script al SSD
echo "[2/4] Copiando script a /data..."
cp hivemq_subscriber.py /data/hivemq_subscriber.py
chmod +x /data/hivemq_subscriber.py

# 3. Instalar servicio systemd
echo "[3/4] Instalando servicio systemd..."
cp hivemq_subscriber.service /etc/systemd/system/
systemctl daemon-reload
systemctl enable hivemq_subscriber.service

# 4. Arrancar servicio
echo "[4/4] Arrancando servicio..."
systemctl start hivemq_subscriber.service

echo ""
echo "=== Instalación completa ==="
echo "Ver logs: journalctl -u hivemq_subscriber -f"
echo "Estado:   systemctl status hivemq_subscriber"
