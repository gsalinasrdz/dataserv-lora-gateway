#pragma once

// ── WiFi ─────────────────────────────────────────────────────────────────────
// Red local donde esta el servidor DATASERV (PC dev o Jetson Nano)
#define WIFI_SSID       "INFINITUM37B9"
#define WIFI_PASS       "PtdUEY2DFg"
#define WIFI_SSID2      "INFINITUMCFB4_2.4"
#define WIFI_PASS2      "4319831251"
#define WIFI_TIMEOUT_MS 15000
#define WIFI_AP_SSID    "DATASERV-Config"
#define WIFI_AP_PASS    "dataserv123"

// ── MQTT Broker ──────────────────────────────────────────────────────────────
// HiveMQ Cloud — TLS puerto 8883 — funciona desde cualquier red WiFi
// Crear cuenta en: console.hivemq.cloud (plan free)
// Reemplazar los tres valores con los de tu cluster HiveMQ
#define MQTT_HOST       "66ea828c1bc9487085e04da4fd7f47b2.s1.eu.hivemq.cloud"
#define MQTT_PORT       8883                            // TLS obligatorio
#define MQTT_USER       "dataserv_gw"                  // <-- usuario HiveMQ
#define MQTT_PASS       "Dserv2026!HiveMQ"
#define MQTT_CLIENT_ID  "heltec-gateway-01"
#define MQTT_TOPIC_BASE "gateway/nodos"   // → gateway/nodos/{nodo_id}/data
#define MQTT_KEEPALIVE  60

// ── LoRa P2P ─────────────────────────────────────────────────────────────────
// Debe coincidir exactamente con los nodos
#define LORA_FREQ       915.0f
#define LORA_BW         125.0f
#define LORA_SF         9
#define LORA_CR         7
#define LORA_POWER      14
#define LORA_PREAMBLE   8
#define LORA_SYNC_WORD  0x34

// ── Pines OLED SSD1306 (128x64) ──────────────────────────────────────────────
#define OLED_SDA        17
#define OLED_SCL        18
#define OLED_RST        21
#define OLED_ADDR       0x3C
#define OLED_WIDTH      128
#define OLED_HEIGHT     64

// ── Pines especiales HELTEC v3 ───────────────────────────────────────────────
#define VEXT_CTRL       36            // Alimentacion externa radio+OLED (LOW=ON)

// ── Pines LoRa SX1262 ────────────────────────────────────────────────────────
#define LORA_NSS        8
#define LORA_SCK        9
#define LORA_MOSI       10
#define LORA_MISO       11
#define LORA_RST        12
#define LORA_DIO1       14
#define LORA_BUSY       13

// ── InfluxDB escritura directa ────────────────────────────────────────────────
// Deshabilitado — el gateway opera en red externa, no alcanza InfluxDB local.
// El Jetson suscribe a HiveMQ y escribe a InfluxDB (ver jetson/hivemq_subscriber.py)
#define INFLUX_HOST     "192.168.1.66"
#define INFLUX_PORT     8086
#define INFLUX_DB       "dataserv"
#define INFLUX_ENABLED  0
