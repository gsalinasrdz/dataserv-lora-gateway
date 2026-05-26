#!/usr/bin/env python3
"""
DATASERV Edge AI - Anomaly Detector
Jetson Nano - Consume MQTT, detecta anomalias, publica alertas y escribe a InfluxDB
"""
import json
import time
import logging
import numpy as np
import paho.mqtt.client as mqtt
from collections import deque
from influxdb_client import InfluxDBClient, Point, WritePrecision
from influxdb_client.client.write_api import SYNCHRONOUS

logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s [%(levelname)s] %(message)s',
    handlers=[
        logging.FileHandler('/home/dataserv/dataserv-edge/logs/anomaly.log'),
        logging.StreamHandler()
    ]
)
log = logging.getLogger(__name__)

with open('/home/dataserv/dataserv-edge/config/config.json') as f:
    CFG = json.load(f)

INFLUX = CFG['influxdb']
MQTT_CFG = CFG['mqtt']
AD_CFG = CFG['anomaly_detector']
WINDOW = AD_CFG['window_size']
THRESHOLD = AD_CFG['threshold_zscore']

buffers = {}

influx_client = InfluxDBClient(
    url=INFLUX['url'],
    token=INFLUX['token'],
    org=INFLUX['org']
)
write_api = influx_client.write_api(write_options=SYNCHRONOUS)


def detect_anomaly(node_id, field, value):
    key = f"{node_id}_{field}"
    if key not in buffers:
        buffers[key] = deque(maxlen=WINDOW)
    buf = buffers[key]
    buf.append(value)
    if len(buf) < WINDOW // 2:
        return False, 0.0
    mean = np.mean(buf)
    std = np.std(buf)
    if std == 0:
        return False, 0.0
    z = abs((value - mean) / std)
    return z > THRESHOLD, round(z, 2)


def on_connect(client, userdata, flags, rc):
    if rc == 0:
        log.info(f"MQTT conectado a {MQTT_CFG['broker']}")
        client.subscribe(MQTT_CFG['topic_subscribe'])
        log.info(f"Suscrito a {MQTT_CFG['topic_subscribe']}")
    else:
        log.error(f"MQTT error conexion rc={rc}")


def on_message(client, userdata, msg):
    try:
        payload = json.loads(msg.payload.decode())
        node_id = payload.get('node_id', msg.topic.split('/')[-1])
        timestamp = time.time_ns()

        anomalies = []
        for field in AD_CFG['features']:
            if field not in payload:
                continue
            value = float(payload[field])
            is_anomaly, z_score = detect_anomaly(node_id, field, value)

            if is_anomaly:
                anomalies.append({'field': field, 'value': value, 'z_score': z_score})
                log.warning(f"ANOMALIA {node_id} {field}={value} z={z_score}")

                point = (
                    Point("anomaly_events")
                    .tag("node_id", node_id)
                    .tag("field", field)
                    .field("value", value)
                    .field("z_score", z_score)
                    .time(timestamp, WritePrecision.NANOSECONDS)
                )
                write_api.write(bucket=INFLUX['bucket'], record=point)

        if anomalies:
            alert = {
                'node_id': node_id,
                'timestamp': time.time(),
                'anomalies': anomalies
            }
            client.publish(MQTT_CFG['topic_anomaly'], json.dumps(alert))
            log.info(f"Alerta publicada: {MQTT_CFG['topic_anomaly']}")

    except Exception as e:
        log.error(f"Error procesando mensaje: {e}")


def main():
    log.info("=== DATASERV Anomaly Detector iniciando ===")
    client = mqtt.Client(client_id="jetson-anomaly-detector")
    if MQTT_CFG.get('username'):
        client.username_pw_set(MQTT_CFG['username'], MQTT_CFG['password'])
    client.on_connect = on_connect
    client.on_message = on_message

    while True:
        try:
            client.connect(MQTT_CFG['broker'], MQTT_CFG['port'], keepalive=60)
            client.loop_forever()
        except Exception as e:
            log.error(f"Conexion perdida: {e} - reintentando en 10s")
            time.sleep(10)


if __name__ == '__main__':
    main()
