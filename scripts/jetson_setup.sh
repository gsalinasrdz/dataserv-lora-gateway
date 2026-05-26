#!/bin/bash
# Post-instalacion Jetson Nano - DATASERV Edge AI Node
set -e

INFLUX_URL="http://172.23.108.241:8086"
INFLUX_TOKEN="YxrwKqn7cCod9__Y2Ve-X_93ducomsskAB3X4c48Rdgsdf243WUTe7IHMUXfFBaoy72qev9cUyELkKcvxvQ7Yg=="
INFLUX_ORG="dataserv"
INFLUX_BUCKET="hvac_data"
MQTT_BROKER="172.23.108.241"

echo "================================================"
echo "  DATASERV Jetson Nano Setup"
echo "  $(date)"
echo "================================================"

# ── 1. Sistema base ───────────────────────────────────────────────────────────
echo ""
echo "[1/8] Actualizando sistema..."
sudo apt-get update -qq
sudo apt-get upgrade -y -qq
sudo apt-get install -y -qq \
    python3-pip \
    python3-dev \
    git \
    curl \
    wget \
    htop \
    mosquitto-clients \
    net-tools \
    i2c-tools \
    build-essential \
    libssl-dev \
    libffi-dev
echo "Sistema base OK"

# ── 2. SSH permanente ─────────────────────────────────────────────────────────
echo ""
echo "[2/8] Configurando SSH..."
sudo systemctl enable ssh
sudo systemctl start ssh
IP=$(hostname -I | awk '{print $1}')
echo "SSH habilitado - IP: $IP"

# ── 3. Python packages ────────────────────────────────────────────────────────
echo ""
echo "[3/8] Instalando Python packages..."
pip3 install --quiet \
    influxdb-client \
    paho-mqtt \
    numpy \
    pandas \
    scikit-learn \
    joblib \
    requests
echo "Python packages OK"

# ── 4. PyTorch para Jetson (ARM/CUDA) ────────────────────────────────────────
echo ""
echo "[4/8] Instalando PyTorch para Jetson Nano (JetPack 4.6)..."
# Wheel oficial NVIDIA para JetPack 4.6 - Python 3.6/3.8
TORCH_URL="https://developer.download.nvidia.com/compute/redist/jp/v46/pytorch/torch-1.10.0a0+git36449ea-cp36-cp36m-linux_aarch64.whl"

# Detectar version python
PY_VER=$(python3 -c "import sys; print(f'{sys.version_info.major}{sys.version_info.minor}')")
if [ "$PY_VER" = "38" ]; then
    TORCH_URL="https://developer.download.nvidia.com/compute/redist/jp/v46/pytorch/torch-1.10.0a0+git36449ea-cp38-cp38-linux_aarch64.whl"
fi

wget -q --show-progress "$TORCH_URL" -O /tmp/torch.whl 2>/dev/null || echo "WARN: descarga PyTorch fallida, instalar manualmente"
if [ -f /tmp/torch.whl ]; then
    pip3 install /tmp/torch.whl --quiet
    echo "PyTorch OK"
else
    echo "SKIP: PyTorch - instalar manualmente desde developer.nvidia.com"
fi

# ── 5. Estructura del proyecto ────────────────────────────────────────────────
echo ""
echo "[5/8] Creando estructura de proyecto..."
mkdir -p /home/$USER/dataserv-edge/{models,data,logs,config}

cat > /home/$USER/dataserv-edge/config/config.json << EOF
{
    "influxdb": {
        "url": "$INFLUX_URL",
        "token": "$INFLUX_TOKEN",
        "org": "$INFLUX_ORG",
        "bucket": "$INFLUX_BUCKET"
    },
    "mqtt": {
        "broker": "$MQTT_BROKER",
        "port": 1883,
        "topic_subscribe": "dataserv/hvac/#",
        "topic_anomaly": "dataserv/anomaly"
    },
    "anomaly_detector": {
        "window_size": 20,
        "threshold_zscore": 3.0,
        "features": ["temperatura", "humedad", "presion", "corriente"]
    }
}
EOF
echo "Estructura OK: /home/$USER/dataserv-edge/"

# ── 6. Script detector de anomalias ──────────────────────────────────────────
echo ""
echo "[6/8] Instalando anomaly detector..."
cat > /home/$USER/dataserv-edge/anomaly_detector.py << 'PYEOF'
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

# Buffers por nodo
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
                anomalies.append({
                    'field': field,
                    'value': value,
                    'z_score': z_score
                })
                log.warning(f"ANOMALIA {node_id} {field}={value} z={z_score}")

                # Escribir anomalia a InfluxDB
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
PYEOF
chmod +x /home/$USER/dataserv-edge/anomaly_detector.py
echo "Anomaly detector OK"

# ── 7. Servicio systemd ───────────────────────────────────────────────────────
echo ""
echo "[7/8] Configurando servicio systemd..."
sudo bash -c "cat > /etc/systemd/system/dataserv-anomaly.service << EOF
[Unit]
Description=DATASERV Edge AI Anomaly Detector
After=network.target
Wants=network-online.target

[Service]
Type=simple
User=$USER
WorkingDirectory=/home/$USER/dataserv-edge
ExecStart=/usr/bin/python3 /home/$USER/dataserv-edge/anomaly_detector.py
Restart=always
RestartSec=10
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF"

sudo systemctl daemon-reload
sudo systemctl enable dataserv-anomaly
echo "Servicio systemd registrado (no iniciado aun)"

# ── 8. Test conectividad ──────────────────────────────────────────────────────
echo ""
echo "[8/8] Verificando conectividad con servidor DATASERV..."

echo -n "  InfluxDB ($INFLUX_URL): "
HTTP=$(curl -s -o /dev/null -w "%{http_code}" --max-time 5 \
    -H "Authorization: Token $INFLUX_TOKEN" \
    "$INFLUX_URL/api/v2/orgs" 2>/dev/null)
[ "$HTTP" = "200" ] && echo "OK ($HTTP)" || echo "FALLO ($HTTP)"

echo -n "  MQTT ($MQTT_BROKER:1883): "
mosquitto_pub -h $MQTT_BROKER -p 1883 -t "dataserv/jetson/ping" \
    -m "{\"msg\":\"jetson online\",\"ts\":$(date +%s)}" --quiet 2>/dev/null \
    && echo "OK" || echo "FALLO"

echo ""
echo "================================================"
echo "  Setup completo!"
echo ""
echo "  Iniciar detector:"
echo "    sudo systemctl start dataserv-anomaly"
echo ""
echo "  Ver logs:"
echo "    journalctl -u dataserv-anomaly -f"
echo ""
echo "  SSH desde Windows:"
echo "    ssh $USER@$IP"
echo "================================================"
