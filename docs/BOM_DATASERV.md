# BOM — DATASERV LoRa HVAC Gateway
**Versión:** 1.0  
**Responsable:** GSALINAS  
**Empresa:** DATASERV SA DE CV, Coahuila México  
**Fecha:** 2026-05-13

---

## 1. Electrónica / Módulos

| # | Componente | Modelo | Cant. | Precio Unit. (MXN) | Total (MXN) | Proveedor sugerido |
|---|---|---|---|---|---|---|
| 1 | Microcontrolador LoRa Gateway | Heltec WiFi LoRa 32 V3 (ESP32-S3 + SX1262) | 1 | $650 | $650 | Hetpro-store.com |
| 2 | Microcontrolador LoRa Nodo | Heltec WiFi LoRa 32 V3 (ESP32-S3 + SX1262) | 3 | $650 | $1,950 | Hetpro-store.com |
| 3 | Sensor temperatura | DS18B20 impermeable con cable 1m | 3 | $85 | $255 | Sigmaelectronica.mx |
| 4 | Sensor corriente | ACS712 30A módulo | 1 | $120 | $120 | Sigmaelectronica.mx |
| 5 | Sensor presión | HX710B + transductor 0-1.2MPa | 1 | $350 | $350 | Mercado Libre MX |
| 6 | Servidor IoT — SBC (actual) | NVIDIA Jetson Nano 2GB | 1 | $3,200 | $3,200 | Mercado Libre MX / Mouser |
| 6b | Almacenamiento servidor | SSD USB 240GB (Kingston / SanDisk) | 1 | $420 | $420 | Mercado Libre MX |
| 6c | Servidor IoT — SBC alt. económica ⭐ | Raspberry Pi 5 4GB | 1 | $2,600 | $2,600 | Hetpro-store.com / Amazon MX |
| 6d | Servidor IoT — SBC alt. expansión | Jetson Nano 4GB | 1 | $5,200 | $5,200 | Mouser MX / Digi-Key |
| 6e | Servidor IoT — SBC alt. edge AI | Jetson Orin Nano 4GB | 1 | $9,800 | $9,800 | Mouser MX / Digi-Key |
| 6f | Servidor IoT — SBC alt. precio/potencia | Orange Pi 5 Plus 8GB | 1 | $2,800 | $2,800 | Amazon MX / Mercado Libre |
| 7 | Resistencia pull-up DS18B20 | 4.7 kΩ 1/4W | 6 | $2 | $12 | Sigmaelectronica.mx |

**Subtotal electrónica: ~$6,957 MXN**

---

## 2. Antenas RF — 915 MHz

### Gateway (punto central, fijo)

| # | Componente | Especificación | Cant. | Precio Unit. (MXN) | Total (MXN) | Proveedor |
|---|---|---|---|---|---|---|
| 8 | Antena omnidireccional fiberglass | 5 dBi 915MHz N-Female | 1 | $350 | $350 | Hetpro-store.com / Mercado Libre |
| 9 | Cable RF baja pérdida | LMR-200, N-Male → RP-SMA Male, 1m | 1 | $150 | $150 | Sigmaelectronica.mx |
| 10 | Adaptador RF | RP-SMA Male → SMA Female (si aplica) | 1 | $50 | $50 | Mercado Libre MX |

**Subtotal antena gateway: ~$550 MXN**

### Nodos (por unidad)

| # | Componente | Especificación | Cant. | Precio Unit. (MXN) | Total (MXN) | Proveedor |
|---|---|---|---|---|---|---|
| 11 | Pigtail U.FL → RP-SMA | U.FL hembra → RP-SMA hembra panel, 15cm | 3 | $80 | $240 | Mercado Libre MX |
| 12 | Antena dipolo LoRa | 3 dBi 915MHz RP-SMA macho | 3 | $120 | $360 | Hetpro-store.com |

**Subtotal antenas nodos (3 nodos): ~$600 MXN**

---

## 3. Gabinetes / Instalación

| # | Componente | Especificación | Cant. | Precio Unit. (MXN) | Total (MXN) | Proveedor |
|---|---|---|---|---|---|---|
| 13 | Gabinete plástico IP65 | 150x100x70mm con riel DIN | 4 | $180 | $720 | Sigmaelectronica.mx |
| 14 | Fuente de alimentación | 5V 2A micro-USB o USB-C | 4 | $120 | $480 | Mercado Libre MX |
| 15 | Riel DIN 35mm | 30cm | 2 | $45 | $90 | Sigmaelectronica.mx |
| 16 | Tornillería / borneras | Surtido M3 + borneras 2P | 1 | $80 | $80 | Sigmaelectronica.mx |

**Subtotal instalación: ~$1,370 MXN**

---

## 4. Software / Licencias

| Componente | Versión | Licencia | Costo |
|---|---|---|---|
| PlatformIO + Arduino framework | 6.x | Open Source | $0 |
| RadioLib | 6.4.0 | MIT | $0 |
| Mosquitto MQTT Broker | 1.4.15 | EPL | $0 |
| InfluxDB | 1.8.10 | MIT | $0 |
| Grafana | 7.5.17 | AGPL | $0 |
| Node.js gateway service | — | — | $0 |

**Subtotal software: $0 MXN**

---

## Resumen de Costos

| Categoría | Total (MXN) |
|---|---|
| Electrónica / Módulos | $6,957 |
| Antena Gateway | $550 |
| Antenas Nodos (3x) | $600 |
| Gabinetes / Instalación | $1,370 |
| Software | $0 |
| **TOTAL ESTIMADO** | **$9,477 MXN** |

> *Precios estimados Mayo 2026. No incluye IVA. Cotizar con proveedores para precio exacto.*

---

## Proveedores

| Proveedor | Especialidad | Web |
|---|---|---|
| Hetpro-store.com | Módulos IoT, Heltec, antenas LoRa | hetpro-store.com |
| Sigmaelectronica.mx | Componentes electrónicos, sensores, gabinetes | sigmaelectronica.mx |
| Mercado Libre MX | Accesorios RF, pigtails, fuentes | mercadolibre.com.mx |
| Mouser Electronics | Componentes industriales, Taoglas, Molex | mouser.com/mx |
| Digi-Key | Catálogo completo, envío México | digikey.com |

---

## Nodos Planificados

| ID Nodo | Tipo | Sensores | Estado |
|---|---|---|---|
| SLORA001 | SLORA-TEMP | DS18B20 temperatura | ✅ Flasheado y operativo |
| SLORA002 | SLORA-CURR | ACS712 corriente + DS18B20 | 🔲 Pendiente firmware |
| SLORA003 | SLORA-PRES | Sensor presión + DS18B20 | 🔲 Pendiente firmware |

---

## Stack Tecnológico Operativo

```
SLORA001 ──LoRa 915MHz──► Gateway Heltec V3
                              │
                              ▼ WiFi
                         Jetson Nano 2GB
                         ├── Mosquitto :1883
                         ├── InfluxDB 1.8.10 :8086
                         └── Grafana 7.5.17 :3000
                                   │
                                   ▼
                         Dashboard HVAC Industrial
                         (temperatura, RSSI, SNR, paquetes)
```
