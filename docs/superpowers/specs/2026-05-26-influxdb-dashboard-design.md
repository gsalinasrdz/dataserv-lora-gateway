# DATASERV HVAC — Dashboard Web Industrial

**Fecha:** 2026-05-26
**Estado:** Aprobado
**Autor:** gsalinasrdz@gmail.com

---

## Objetivo

Construir un dashboard web industrial accesible desde internet que consuma datos de InfluxDB (temperatura, RSSI, SNR de 5 nodos LoRa) y envíe alertas por email cuando un valor sale de rango.

---

## Arquitectura

```
Nodos LoRa → Gateway ESP32 → HiveMQ Cloud → Jetson Nano
                                                   │
                                         hivemq_subscriber.py
                                                   │
                                            InfluxDB :8086
                                            db=dataserv
                                            measurement=sensor
                                                   │
                                         FastAPI :8000 (nuevo)
                                                   │
                                         Tailscale Funnel
                                                   │
                                    https://jetson.tailnet.ts.net
                                                   │
                                            Browser cliente
```

**Decisiones clave:**
- FastAPI corre **en el Jetson Nano** — acceso directo a InfluxDB en `localhost:8086`, sin exponer la DB
- Acceso público via **Tailscale Funnel** — HTTPS automático, sin abrir puertos en router, URL fija
- El servicio existente `hivemq_subscriber.py` no se modifica

---

## Stack

| Componente | Tecnología |
|---|---|
| Backend | FastAPI + Uvicorn |
| Templates | Jinja2 |
| Gráficas | Chart.js (CDN) |
| Estilo | HMI Panel Dark (CSS custom) |
| DB | InfluxDB v1 HTTP API (ya existente) |
| Alertas | smtplib — SMTP cPanel dominio propio |
| Deploy | systemd unit en Jetson Nano |
| Acceso público | Tailscale Funnel |

---

## Estructura de archivos

```
jetson/dashboard/
├── main.py                    # FastAPI app + background task alertas
├── influx.py                  # Queries a InfluxDB
├── alerts.py                  # Evaluación umbrales + envío email
├── config.json                # Umbrales, SMTP, destinatarios
├── templates/
│   ├── index.html             # Dashboard HMI principal
│   └── historial.html         # Gráficas históricas Chart.js
├── static/
│   └── style.css              # Tema HMI Dark
└── dataserv-dashboard.service # systemd unit
```

---

## Rutas

| Ruta | Método | Descripción |
|---|---|---|
| `/` | GET | Dashboard principal — último valor por nodo + alertas activas |
| `/historial` | GET | Gráficas históricas — últimas 24h, selección de nodo |
| `/api/status` | GET | JSON con estado actual de todos los nodos (para auto-refresh JS cada 30s) |
| `/api/historial/{nodo_id}` | GET | Series de tiempo JSON para Chart.js |

---

## Vistas

### `GET /` — Dashboard principal (HMI Panel Dark)

- Fondo `#2b2b3b`, tarjetas `#1e1e2e`, acentos `#64ffda`, alertas `#ff5252`
- **5 tarjetas de nodo** mostrando:
  - Nombre del nodo (SLORA001–005) y descripción (Ambiente, Inyección, etc.)
  - Temperatura actual con color según estado (verde normal / rojo alerta / gris offline)
  - Indicador LED (glow verde / rojo pulsante / gris)
  - RSSI y SNR
  - Estado textual: NORMAL / ALERTA / OFFLINE
- **Banner de alertas activas** en rojo si hay alguna
- **Gráfica Chart.js** con historial 2h de todos los nodos
- **Auto-refresh** via `setInterval` cada 30s — llama `/api/status` y actualiza DOM sin recargar página

### `GET /historial`

- Selector de nodo (dropdown)
- Selector de rango: 1h / 6h / 24h / 7d
- Gráfica Chart.js línea — temperatura, con ejes RSSI/SNR secundarios opcionales
- Tabla de estadísticas: min / max / promedio / total lecturas en el rango

---

## Sistema de alertas

### Tipos de alerta

| Tipo | Condición | Acción |
|---|---|---|
| Temperatura fuera de rango | `temp < min` o `temp > max` | Email inmediato |
| RSSI bajo | `rssi < -100 dBm` | Email inmediato |
| Nodo offline | Sin datos por más de 5 min | Email inmediato |
| Resolución | Nodo vuelve a rango normal | Email de "alerta resuelta" |

### Umbrales por nodo (en `config.json`)

```json
{
  "nodos": {
    "SLORA001": { "nombre": "Ambiente",   "temp_min": 10,  "temp_max": 45, "rssi_min": -100, "timeout_min": 5 },
    "SLORA002": { "nombre": "Inyección",  "temp_min":  0,  "temp_max": 30, "rssi_min": -100, "timeout_min": 5 },
    "SLORA003": { "nombre": "Líquido",    "temp_min": -10, "temp_max": 30, "rssi_min": -100, "timeout_min": 5 },
    "SLORA004": { "nombre": "Vapor",      "temp_min": -20, "temp_max": 20, "rssi_min": -100, "timeout_min": 5 },
    "SLORA005": { "nombre": "Exterior",   "temp_min":   0, "temp_max": 50, "rssi_min": -100, "timeout_min": 5 }
  }
}
```

### Deduplicación

- Estado de alertas activas en memoria (`dict` en `alerts.py`)
- No reenvía email si la alerta ya está activa para ese nodo
- Sí envía cuando el nodo se recupera ("alerta resuelta")
- Reinicio del servicio limpia estado en memoria (comportamiento aceptable)

### Email (SMTP cPanel)

```json
{
  "email": {
    "smtp_host": "mail.tudominio.com",
    "smtp_port": 587,
    "user": "alertas@tudominio.com",
    "password": "***",
    "from": "alertas@tudominio.com",
    "to": ["gsalinasrdz@gmail.com"]
  }
}
```

Asunto: `⚠️ ALERTA DATASERV — SLORA004 Vapor: −3.0°C (rango −20 a 20°C)`

---

## InfluxDB — Queries

```python
# Último valor por nodo
SELECT last("temperatura"), last("rssi"), last("snr")
FROM "sensor"
WHERE "nodo_id" = '{nodo_id}'

# Series de tiempo históricas
SELECT mean("temperatura"), mean("rssi"), mean("snr")
FROM "sensor"
WHERE "nodo_id" = '{nodo_id}' AND time > now() - {horas}h
GROUP BY time(1m) fill(previous)
```

InfluxDB v1 HTTP API — `GET http://localhost:8086/query?db=dataserv&q=...`

---

## Deploy en Jetson Nano

```bash
# 1. Dependencias
pip3 install fastapi uvicorn jinja2

# 2. Tailscale Funnel (una sola vez)
tailscale funnel 8000

# 3. Servicio systemd
sudo cp dataserv-dashboard.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable dataserv-dashboard
sudo systemctl start dataserv-dashboard
```

---

## Fuera de alcance

- Autenticación de usuarios (no requerida por ahora)
- Escritura de datos desde el dashboard (solo lectura)
- Integración con Grafana (se mantiene independiente)
- Retención o migración de datos en InfluxDB
