# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Proyecto

Sistema IoT industrial para monitoreo HVAC con nodos LoRa P2P. Dos firmwares ESP32, un subscriber Python en Jetson Nano, y scripts de infraestructura para InfluxDB/Grafana.

**Flujo de datos:**
```
Nodo ESP32 → LoRa P2P → Gateway ESP32 → HiveMQ Cloud (TLS:8883) → Jetson Nano → InfluxDB :8086 → Grafana
```

## Comandos PlatformIO

Todos los comandos se ejecutan desde la carpeta del proyecto correspondiente (`firmware/gateway/` o `firmware/nodo/`).

```bash
# Compilar
pio run -e heltec_gateway
pio run -e heltec_nodo

# Flashear
pio run -e heltec_gateway -t upload
pio run -e heltec_nodo -t upload

# Monitor serial (115200 baud)
pio device monitor -e heltec_gateway
pio device monitor -e heltec_nodo

# Compilar y flashear en un paso
pio run -e heltec_gateway -t upload && pio device monitor -e heltec_gateway
```

**OTA (gateway en producción):** Portal web → pestaña "OTA" → subir `.pio/build/heltec_gateway/firmware.bin`

## Comandos Jetson

```bash
# Instalar dependencia
pip3 install paho-mqtt

# Ejecutar manual
python3 /data/hivemq_subscriber.py

# Servicio systemd
sudo systemctl start hivemq_subscriber
sudo systemctl status hivemq_subscriber
sudo journalctl -u hivemq_subscriber -f
```

## Arquitectura

### firmware/nodo/
Arduino loop simple. Lee DS18B20 cada `TX_INTERVAL_MS` (30s), serializa JSON y transmite por LoRa.

Payload TX:
```json
{"nodo_id":"SLORA001","equipo":"SLORA-TEMP","temperatura":28.3,"tx":42}
```

**Antes de flashear cada nodo:** cambiar `NODO_ID` y `EQUIPO_TIPO` en `firmware/nodo/include/config.h`.

### firmware/gateway/
Arquitectura FreeRTOS dual-core — 4 tasks:

| Task | Core | Prioridad | Responsabilidad |
|---|---|---|---|
| `taskLoRa` | 1 (APP_CPU) | 3 | Escuchar radio SX1262, ISR DIO1 |
| `taskMqtt` | 0 (PRO_CPU) | 2 | MQTT loop, reconexión, drain `loraQ` |
| `taskPortal` | 0 | 1 | Web server, DNS captive portal |
| `taskOled` | 0 | 1 | Display cada 5s |

**Invariante crítica:** `mqtt.publish()` solo puede llamarse desde Core 0 (`taskMqtt`). Los paquetes recibidos en `taskLoRa` se pasan via `loraQ` (FreeRTOS queue, tamaño 8). Romper esto causa crashes por acceso concurrente al stack WiFi.

El estado compartido entre tasks (`rxCount`, `lastNodo`, `lastTemp`, etc.) está protegido por `stateMux`. El log circular (24 líneas) está protegido por `logMux`.

La configuración en tiempo de ejecución (WiFi, MQTT, nombre del gateway) se persiste en NVS via `ESP32 Preferences`, namespaces: `wifi_cfg`, `mqtt_cfg`, `gw_cfg`. Los valores de `config.h` son fallback si NVS está vacío.

### jetson/hivemq_subscriber.py
Suscribe a `gateway/nodos/+/data` en HiveMQ Cloud y escribe a InfluxDB local via HTTP line protocol. Reconexión automática con backoff (paho). Corre como systemd en `/data/hivemq_subscriber.py`.

## Parámetros LoRa — deben coincidir exactamente

```
Frecuencia:   915.0 MHz (banda ISM México / ITU Región 2)
Bandwidth:    125 kHz
SF:           9
Coding Rate:  7
Sync Word:    0x34 (privado — diferencia de redes LoRaWAN que usan 0x12)
Potencia TX:  14 dBm
Preámbulo:    8 símbolos
```

Cualquier diferencia entre nodo y gateway hace que los paquetes sean ignorados silenciosamente.

## Hardware — HELTEC WiFi LoRa 32 v3

**VEXT_CTRL (GPIO36):** Controla la alimentación del radio SX1262 y el OLED. `LOW = encendido`. Debe setearse antes de inicializar LoRa o el OLED. Olvidar esto resulta en error de init del radio sin mensaje claro.

Pines SX1262: NSS=8, SCK=9, MOSI=10, MISO=11, RST=12, DIO1=14, BUSY=13  
Pines OLED I2C: SDA=17, SCL=18, RST=21, addr=0x3C  
DS18B20: GPIO26 (requiere pull-up 4.7kΩ a 3.3V)

## Portal web del Gateway

Accesible en `http://dataserv-gateway.local` (mDNS) o por IP. Disponible tanto en modo STA (conectado a WiFi) como en modo AP (`DATASERV-Config` / `dataserv123`) cuando no hay WiFi configurado.

Endpoints API: `GET /api/status`, `GET /api/log`, `GET /api/scan`

## InfluxDB

El gateway tiene `INFLUX_ENABLED 0` — **no escribe directamente a InfluxDB**. El gateway opera en red externa (cualquier WiFi), solo tiene acceso a HiveMQ Cloud. El Jetson es quien tiene acceso local a InfluxDB y hace las escrituras.

Measurement: `sensor`, tag: `nodo_id`, fields: `temperatura`, `rssi`, `snr`
