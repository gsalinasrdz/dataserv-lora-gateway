#!/usr/bin/env python3
"""
DATASERV — HiveMQ Cloud Subscriber
Suscribe a HiveMQ Cloud y escribe cada paquete LoRa en InfluxDB local.

Flujo:
  Gateway ESP32 → HiveMQ Cloud (TLS:8883) → este script → InfluxDB :8086

Instalar dependencia:
  pip3 install paho-mqtt

Ejecutar manual:
  python3 /data/hivemq_subscriber.py

Servicio systemd: ver hivemq_subscriber.service
"""

import ssl
import json
import time
import logging
import urllib.request
import urllib.error
import paho.mqtt.client as mqtt

# ── Configuración HiveMQ Cloud ────────────────────────────────────────────────
HIVEMQ_HOST = "66ea828c1bc9487085e04da4fd7f47b2.s1.eu.hivemq.cloud"
HIVEMQ_PORT = 8883
HIVEMQ_USER = "dataserv_gw"                    # <-- usuario HiveMQ
HIVEMQ_PASS = "Dserv2026!HiveMQ"
HIVEMQ_CLIENT_ID = "jetson-subscriber-01"

# Tema que publica el gateway
TOPIC_SUBSCRIBE = "gateway/nodos/+/data"

# ── Configuración InfluxDB local ──────────────────────────────────────────────
INFLUX_URL  = "http://127.0.0.1:8086/write?db=dataserv&precision=s"
INFLUX_DB   = "dataserv"

# ── Logging ───────────────────────────────────────────────────────────────────
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    datefmt="%Y-%m-%d %H:%M:%S"
)
log = logging.getLogger("hivemq_sub")

# ── Escritura InfluxDB ────────────────────────────────────────────────────────
def influx_write(nodo_id: str, temperatura: float, rssi: int, snr: float) -> bool:
    """Escribe una lectura en InfluxDB usando line protocol HTTP."""
    line = (
        f"sensor,nodo_id={nodo_id} "
        f"temperatura={temperatura:.2f},rssi={rssi}i,snr={snr:.1f}"
    )
    try:
        data = line.encode("utf-8")
        req = urllib.request.Request(
            INFLUX_URL,
            data=data,
            headers={"Content-Type": "text/plain"}
        )
        with urllib.request.urlopen(req, timeout=5) as resp:
            code = resp.getcode()
            if code == 204:
                log.info("[InfluxDB] OK  %s  temp=%.2f rssi=%d snr=%.1f",
                         nodo_id, temperatura, rssi, snr)
                return True
            log.warning("[InfluxDB] HTTP %d", code)
            return False
    except urllib.error.URLError as e:
        log.error("[InfluxDB] Error: %s", e)
        return False

# ── Callbacks MQTT ────────────────────────────────────────────────────────────
def on_connect(client, userdata, flags, rc, properties=None):
    if rc == 0:
        log.info("[MQTT] Conectado a HiveMQ Cloud — suscribiendo a %s", TOPIC_SUBSCRIBE)
        client.subscribe(TOPIC_SUBSCRIBE, qos=1)
    else:
        log.error("[MQTT] Fallo de conexión rc=%d", rc)

def on_disconnect(client, userdata, rc, properties=None):
    if rc != 0:
        log.warning("[MQTT] Desconectado rc=%d — reintentando...", rc)

def on_message(client, userdata, msg):
    """Recibe paquete del gateway y escribe en InfluxDB."""
    try:
        payload = json.loads(msg.payload.decode("utf-8"))
    except (json.JSONDecodeError, UnicodeDecodeError) as e:
        log.warning("[MQTT] Payload inválido en %s: %s", msg.topic, e)
        return

    nodo_id     = payload.get("nodo_id", "unknown")
    temperatura = float(payload.get("temperatura", 0.0))
    rssi        = int(payload.get("rssi", 0))
    snr         = float(payload.get("snr", 0.0))

    log.info("[LoRa RX] nodo=%s temp=%.2f rssi=%d snr=%.1f",
             nodo_id, temperatura, rssi, snr)

    influx_write(nodo_id, temperatura, rssi, snr)

def on_log(client, userdata, level, buf):
    if level == mqtt.MQTT_LOG_ERR:
        log.debug("[paho] %s", buf)

# ── Main ──────────────────────────────────────────────────────────────────────
def main():
    log.info("DATASERV HiveMQ Subscriber iniciando...")
    log.info("Broker: %s:%d", HIVEMQ_HOST, HIVEMQ_PORT)
    log.info("InfluxDB: %s", INFLUX_URL)

    client = mqtt.Client(
        client_id=HIVEMQ_CLIENT_ID,
        protocol=mqtt.MQTTv311,
        clean_session=True
    )
    client.username_pw_set(HIVEMQ_USER, HIVEMQ_PASS)

    # TLS — verifica certificado del servidor (HiveMQ usa CA pública)
    client.tls_set(cert_reqs=ssl.CERT_REQUIRED, tls_version=ssl.PROTOCOL_TLS)

    client.on_connect    = on_connect
    client.on_disconnect = on_disconnect
    client.on_message    = on_message
    client.on_log        = on_log

    # Reconexión automática integrada en paho
    client.reconnect_delay_set(min_delay=5, max_delay=60)

    while True:
        try:
            client.connect(HIVEMQ_HOST, HIVEMQ_PORT, keepalive=60)
            client.loop_forever()
        except Exception as e:
            log.error("[MQTT] Excepción: %s — reintentando en 10s", e)
            time.sleep(10)

if __name__ == "__main__":
    main()
