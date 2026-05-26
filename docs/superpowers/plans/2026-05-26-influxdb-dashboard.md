# DATASERV HVAC Dashboard — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Construir un dashboard web industrial HMI Dark en FastAPI que muestre temperatura/RSSI/SNR de 5 nodos LoRa desde InfluxDB y envíe alertas por email via SMTP cPanel.

**Architecture:** FastAPI corre en el Jetson Nano con acceso directo a InfluxDB en `localhost:8086`. Las páginas HTML se renderizan con Jinja2 y se refrescan cada 30s via JS. El motor de alertas corre como background task asyncio cada 60s.

**Tech Stack:** Python 3.8+, FastAPI, Uvicorn, Jinja2, Chart.js (CDN), smtplib, InfluxDB v1 HTTP API, Tailscale Funnel, systemd.

**Spec:** `docs/superpowers/specs/2026-05-26-influxdb-dashboard-design.md`

---

## Mapa de archivos

| Archivo | Acción | Responsabilidad |
|---|---|---|
| `jetson/dashboard/config.json` | Crear | Umbrales por nodo + credenciales SMTP |
| `jetson/dashboard/requirements.txt` | Crear | Dependencias Python |
| `jetson/dashboard/influx.py` | Crear | Queries HTTP a InfluxDB v1 |
| `jetson/dashboard/alerts.py` | Crear | Evaluación umbrales + deduplicación + email SMTP |
| `jetson/dashboard/main.py` | Crear | FastAPI: rutas + background task alertas |
| `jetson/dashboard/static/style.css` | Crear | Tema HMI Panel Dark |
| `jetson/dashboard/templates/index.html` | Crear | Dashboard principal con 5 cards + Chart.js |
| `jetson/dashboard/templates/historial.html` | Crear | Gráficas históricas + tabla estadísticas |
| `jetson/dashboard/dataserv-dashboard.service` | Crear | systemd unit para Jetson Nano |
| `jetson/dashboard/tests/test_influx.py` | Crear | Tests unitarios influx.py |
| `jetson/dashboard/tests/test_alerts.py` | Crear | Tests unitarios alerts.py |
| `jetson/dashboard/tests/test_api.py` | Crear | Tests rutas FastAPI con TestClient |

---

## Task 1: Scaffold del proyecto

**Files:**
- Create: `jetson/dashboard/config.json`
- Create: `jetson/dashboard/requirements.txt`
- Create: `jetson/dashboard/tests/__init__.py`

- [ ] **Step 1.1: Crear estructura de directorios en Jetson**

```bash
mkdir -p /data/dashboard/{templates,static,tests}
touch /data/dashboard/tests/__init__.py
```

- [ ] **Step 1.2: Crear `requirements.txt`**

```
fastapi==0.111.0
uvicorn[standard]==0.29.0
jinja2==3.1.4
pytest==8.2.0
httpx==0.27.0
```

- [ ] **Step 1.3: Instalar dependencias**

```bash
cd /data/dashboard
pip3 install -r requirements.txt
```

Salida esperada: `Successfully installed fastapi-0.111.0 uvicorn-...`

- [ ] **Step 1.4: Crear `config.json`**

```json
{
  "influxdb": {
    "url": "http://localhost:8086",
    "db": "dataserv"
  },
  "nodos": {
    "SLORA001": { "nombre": "Ambiente",   "temp_min": 10,  "temp_max": 45, "rssi_min": -100, "timeout_min": 5 },
    "SLORA002": { "nombre": "Inyección",  "temp_min":  0,  "temp_max": 30, "rssi_min": -100, "timeout_min": 5 },
    "SLORA003": { "nombre": "Líquido",    "temp_min": -10, "temp_max": 30, "rssi_min": -100, "timeout_min": 5 },
    "SLORA004": { "nombre": "Vapor",      "temp_min": -20, "temp_max": 20, "rssi_min": -100, "timeout_min": 5 },
    "SLORA005": { "nombre": "Exterior",   "temp_min":   0, "temp_max": 50, "rssi_min": -100, "timeout_min": 5 }
  },
  "alertas": {
    "intervalo_seg": 60
  },
  "email": {
    "smtp_host": "mail.tudominio.com",
    "smtp_port": 587,
    "user": "alertas@tudominio.com",
    "password": "TU_PASSWORD_AQUI",
    "from": "alertas@tudominio.com",
    "to": ["gsalinasrdz@gmail.com"]
  }
}
```

---

## Task 2: Módulo InfluxDB (`influx.py`)

**Files:**
- Create: `jetson/dashboard/influx.py`
- Create: `jetson/dashboard/tests/test_influx.py`

- [ ] **Step 2.1: Escribir los tests primero**

Crear `tests/test_influx.py`:

```python
import json
from unittest.mock import patch, MagicMock
import pytest
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))

import influx

FAKE_CFG = {
    "influxdb": {"url": "http://localhost:8086", "db": "dataserv"},
    "nodos": {
        "SLORA001": {"nombre": "Ambiente", "temp_min": 10, "temp_max": 45, "rssi_min": -100, "timeout_min": 5}
    }
}

LATEST_RESPONSE = {
    "results": [{"series": [{"columns": ["time", "last_temperatura", "last_rssi", "last_snr"],
                              "values": [["2026-05-26T10:00:00Z", 27.3, -82, 8.2]]}]}]
}

HISTORY_RESPONSE = {
    "results": [{"series": [{"columns": ["time", "mean_temperatura", "mean_rssi", "mean_snr"],
                              "values": [
                                  ["2026-05-26T09:00:00Z", 26.5, -81, 8.0],
                                  ["2026-05-26T09:01:00Z", 27.1, -82, 8.1]
                              ]}]}]
}


def make_mock_response(data):
    mock_resp = MagicMock()
    mock_resp.read.return_value = json.dumps(data).encode()
    mock_resp.__enter__ = lambda s: s
    mock_resp.__exit__ = MagicMock(return_value=False)
    return mock_resp


def test_get_latest_returns_node_data():
    with patch("influx.urllib.request.urlopen", return_value=make_mock_response(LATEST_RESPONSE)):
        result = influx.get_latest("SLORA001", FAKE_CFG)
    assert result["temperatura"] == 27.3
    assert result["rssi"] == -82
    assert result["snr"] == 8.2
    assert result["timestamp"] == "2026-05-26T10:00:00Z"


def test_get_latest_returns_none_when_no_series():
    empty = {"results": [{}]}
    with patch("influx.urllib.request.urlopen", return_value=make_mock_response(empty)):
        result = influx.get_latest("SLORA001", FAKE_CFG)
    assert result is None


def test_get_history_returns_list():
    with patch("influx.urllib.request.urlopen", return_value=make_mock_response(HISTORY_RESPONSE)):
        result = influx.get_history("SLORA001", 2, FAKE_CFG)
    assert len(result) == 2
    assert result[0]["temperatura"] == 26.5
    assert result[0]["time"] == "2026-05-26T09:00:00Z"


def test_get_history_returns_empty_on_no_series():
    empty = {"results": [{}]}
    with patch("influx.urllib.request.urlopen", return_value=make_mock_response(empty)):
        result = influx.get_history("SLORA001", 2, FAKE_CFG)
    assert result == []
```

- [ ] **Step 2.2: Verificar que los tests fallan**

```bash
cd /data/dashboard
python3 -m pytest tests/test_influx.py -v
```

Salida esperada: `ERROR ... ModuleNotFoundError: No module named 'influx'`

- [ ] **Step 2.3: Implementar `influx.py`**

```python
import json
import urllib.request
import urllib.parse


def _query(q: str, cfg: dict) -> dict:
    base = cfg["influxdb"]["url"]
    db = cfg["influxdb"]["db"]
    url = f"{base}/query?db={urllib.parse.quote(db)}&q={urllib.parse.quote(q)}"
    with urllib.request.urlopen(url, timeout=5) as resp:
        return json.loads(resp.read().decode())


def get_latest(nodo_id: str, cfg: dict) -> dict | None:
    """Retorna último valor del nodo o None si no hay datos."""
    q = (
        f'SELECT last("temperatura"), last("rssi"), last("snr") '
        f'FROM "sensor" WHERE "nodo_id"=\'{nodo_id}\''
    )
    data = _query(q, cfg)
    try:
        series = data["results"][0]["series"][0]
        cols = series["columns"]
        vals = series["values"][0]
        row = dict(zip(cols, vals))
        return {
            "temperatura": row["last_temperatura"],
            "rssi":        row["last_rssi"],
            "snr":         row["last_snr"],
            "timestamp":   row["time"],
        }
    except (KeyError, IndexError):
        return None


def get_history(nodo_id: str, horas: int, cfg: dict) -> list:
    """Retorna lista de puntos para Chart.js."""
    q = (
        f'SELECT mean("temperatura"), mean("rssi"), mean("snr") '
        f'FROM "sensor" WHERE "nodo_id"=\'{nodo_id}\' '
        f'AND time > now() - {horas}h '
        f'GROUP BY time(1m) fill(previous)'
    )
    data = _query(q, cfg)
    try:
        series = data["results"][0]["series"][0]
        cols = series["columns"]
        return [
            {
                "time":        v[cols.index("time")],
                "temperatura": v[cols.index("mean_temperatura")],
                "rssi":        v[cols.index("mean_rssi")],
                "snr":         v[cols.index("mean_snr")],
            }
            for v in series["values"]
            if v[cols.index("mean_temperatura")] is not None
        ]
    except (KeyError, IndexError):
        return []
```

- [ ] **Step 2.4: Verificar que los tests pasan**

```bash
python3 -m pytest tests/test_influx.py -v
```

Salida esperada:
```
PASSED tests/test_influx.py::test_get_latest_returns_node_data
PASSED tests/test_influx.py::test_get_latest_returns_none_when_no_series
PASSED tests/test_influx.py::test_get_history_returns_list
PASSED tests/test_influx.py::test_get_history_returns_empty_on_no_series
4 passed
```

---

## Task 3: Motor de alertas (`alerts.py`)

**Files:**
- Create: `jetson/dashboard/alerts.py`
- Create: `jetson/dashboard/tests/test_alerts.py`

- [ ] **Step 3.1: Escribir tests**

Crear `tests/test_alerts.py`:

```python
import pytest
from unittest.mock import patch, MagicMock
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))

from alerts import AlertEngine

CFG = {
    "nodos": {
        "SLORA001": {"nombre": "Ambiente", "temp_min": 10, "temp_max": 45, "rssi_min": -100, "timeout_min": 5}
    },
    "email": {
        "smtp_host": "mail.test.com", "smtp_port": 587,
        "user": "a@b.com", "password": "x",
        "from": "a@b.com", "to": ["dest@b.com"]
    }
}


def test_no_alert_when_in_range():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        engine.evaluate("SLORA001", {"temperatura": 25.0, "rssi": -80, "snr": 8.0}, ts=1000)
    mock_send.assert_not_called()


def test_alert_on_temp_high():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        engine.evaluate("SLORA001", {"temperatura": 50.0, "rssi": -80, "snr": 8.0}, ts=1000)
    mock_send.assert_called_once()
    subject = mock_send.call_args[0][0]
    assert "SLORA001" in subject
    assert "temp_alta" in subject.lower() or "50" in subject


def test_alert_not_repeated_while_active():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        engine.evaluate("SLORA001", {"temperatura": 50.0, "rssi": -80, "snr": 8.0}, ts=1000)
        engine.evaluate("SLORA001", {"temperatura": 51.0, "rssi": -80, "snr": 8.0}, ts=1060)
    assert mock_send.call_count == 1


def test_recovery_email_sent():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        engine.evaluate("SLORA001", {"temperatura": 50.0, "rssi": -80, "snr": 8.0}, ts=1000)
        engine.evaluate("SLORA001", {"temperatura": 25.0, "rssi": -80, "snr": 8.0}, ts=1060)
    assert mock_send.call_count == 2
    recovery_subject = mock_send.call_args[0][0]
    assert "RESUELTO" in recovery_subject or "resuelto" in recovery_subject.lower()


def test_offline_alert_after_timeout():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        # primer dato
        engine.evaluate("SLORA001", {"temperatura": 25.0, "rssi": -80, "snr": 8.0}, ts=0)
        # 6 minutos sin dato (timeout=5)
        engine.check_timeouts(ts=360)
    mock_send.assert_called_once()
    subject = mock_send.call_args[0][0]
    assert "OFFLINE" in subject or "offline" in subject.lower()


def test_rssi_alert():
    engine = AlertEngine(CFG)
    with patch.object(engine, "_send_email") as mock_send:
        engine.evaluate("SLORA001", {"temperatura": 25.0, "rssi": -110, "snr": 1.0}, ts=1000)
    mock_send.assert_called_once()
    assert "RSSI" in mock_send.call_args[0][0]
```

- [ ] **Step 3.2: Verificar que los tests fallan**

```bash
python3 -m pytest tests/test_alerts.py -v
```

Salida esperada: `ERROR ... ModuleNotFoundError: No module named 'alerts'`

- [ ] **Step 3.3: Implementar `alerts.py`**

```python
import smtplib
import ssl
from email.mime.text import MIMEText
from email.mime.multipart import MIMEMultipart
import logging

log = logging.getLogger("alerts")


class AlertEngine:
    def __init__(self, cfg: dict):
        self._cfg = cfg
        # {nodo_id: set of active alert keys, e.g. "temp_alta", "rssi", "offline"}
        self._active: dict[str, set] = {}
        # {nodo_id: last seen timestamp}
        self._last_seen: dict[str, float] = {}

    def evaluate(self, nodo_id: str, data: dict, ts: float):
        """Evalúa umbrales para un nodo y dispara alertas si corresponde."""
        ncfg = self._cfg["nodos"].get(nodo_id, {})
        nombre = ncfg.get("nombre", nodo_id)
        if nodo_id not in self._active:
            self._active[nodo_id] = set()

        self._last_seen[nodo_id] = ts
        active = self._active[nodo_id]
        temp = data["temperatura"]
        rssi = data["rssi"]

        new_alerts = set()
        if temp > ncfg.get("temp_max", 999):
            new_alerts.add("temp_alta")
        if temp < ncfg.get("temp_min", -999):
            new_alerts.add("temp_baja")
        if rssi < ncfg.get("rssi_min", -120):
            new_alerts.add("rssi")

        # Disparar nuevas alertas
        for key in new_alerts - active:
            if key == "temp_alta":
                subj = f"⚠️ ALERTA DATASERV — {nodo_id} {nombre}: temp_alta {temp}°C (máx {ncfg['temp_max']}°C)"
            elif key == "temp_baja":
                subj = f"⚠️ ALERTA DATASERV — {nodo_id} {nombre}: temp_baja {temp}°C (mín {ncfg['temp_min']}°C)"
            else:
                subj = f"⚠️ ALERTA DATASERV — {nodo_id} {nombre}: RSSI bajo {rssi} dBm"
            body = (
                f"Nodo: {nodo_id} — {nombre}\n"
                f"Temperatura: {temp}°C\n"
                f"RSSI: {rssi} dBm · SNR: {data.get('snr', '?')} dB\n"
                f"Rango temp: {ncfg.get('temp_min')}°C a {ncfg.get('temp_max')}°C\n"
            )
            self._send_email(subj, body)

        # Resolver alertas que desaparecieron
        for key in active - new_alerts - {"offline"}:
            subj = f"✅ RESUELTO DATASERV — {nodo_id} {nombre}: {key} normalizado"
            self._send_email(subj, f"Nodo {nodo_id} volvió a rango normal.\nTemp: {temp}°C · RSSI: {rssi} dBm")

        # Resolver offline si estaba activo
        if "offline" in active:
            active.discard("offline")
            self._send_email(
                f"✅ RESUELTO DATASERV — {nodo_id} {nombre}: OFFLINE resuelto",
                f"Nodo {nodo_id} volvió a enviar datos.\nTemp: {temp}°C"
            )

        self._active[nodo_id] = new_alerts

    def check_timeouts(self, ts: float):
        """Llama cada 60s para detectar nodos que dejaron de enviar datos."""
        for nodo_id, ncfg in self._cfg["nodos"].items():
            timeout_sec = ncfg.get("timeout_min", 5) * 60
            last = self._last_seen.get(nodo_id)
            active = self._active.setdefault(nodo_id, set())
            if last is not None and (ts - last) > timeout_sec and "offline" not in active:
                nombre = ncfg.get("nombre", nodo_id)
                active.add("offline")
                self._send_email(
                    f"⚠️ ALERTA DATASERV — {nodo_id} {nombre}: OFFLINE (sin datos {int((ts-last)//60)} min)",
                    f"El nodo {nodo_id} no ha enviado datos en {int((ts-last)//60)} minutos."
                )

    def _send_email(self, subject: str, body: str):
        ecfg = self._cfg["email"]
        msg = MIMEMultipart()
        msg["From"] = ecfg["from"]
        msg["To"] = ", ".join(ecfg["to"])
        msg["Subject"] = subject
        msg.attach(MIMEText(body, "plain", "utf-8"))
        try:
            ctx = ssl.create_default_context()
            with smtplib.SMTP(ecfg["smtp_host"], ecfg["smtp_port"], timeout=10) as server:
                server.ehlo()
                server.starttls(context=ctx)
                server.login(ecfg["user"], ecfg["password"])
                server.sendmail(ecfg["from"], ecfg["to"], msg.as_string())
            log.info("[Email] Enviado: %s", subject)
        except Exception as e:
            log.error("[Email] Error al enviar: %s", e)
```

- [ ] **Step 3.4: Verificar que los tests pasan**

```bash
python3 -m pytest tests/test_alerts.py -v
```

Salida esperada:
```
PASSED tests/test_alerts.py::test_no_alert_when_in_range
PASSED tests/test_alerts.py::test_alert_on_temp_high
PASSED tests/test_alerts.py::test_alert_not_repeated_while_active
PASSED tests/test_alerts.py::test_recovery_email_sent
PASSED tests/test_alerts.py::test_offline_alert_after_timeout
PASSED tests/test_alerts.py::test_rssi_alert
6 passed
```

---

## Task 4: FastAPI app (`main.py`) + tests de API

**Files:**
- Create: `jetson/dashboard/main.py`
- Create: `jetson/dashboard/tests/test_api.py`

- [ ] **Step 4.1: Escribir tests de API**

Crear `tests/test_api.py`:

```python
import pytest
from unittest.mock import patch, MagicMock
from fastapi.testclient import TestClient
import sys, os
sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))

FAKE_CFG = {
    "influxdb": {"url": "http://localhost:8086", "db": "dataserv"},
    "nodos": {
        "SLORA001": {"nombre": "Ambiente", "temp_min": 10, "temp_max": 45, "rssi_min": -100, "timeout_min": 5},
        "SLORA002": {"nombre": "Inyección", "temp_min": 0, "temp_max": 30, "rssi_min": -100, "timeout_min": 5}
    },
    "alertas": {"intervalo_seg": 60},
    "email": {"smtp_host": "h", "smtp_port": 587, "user": "u", "password": "p", "from": "f", "to": []}
}

FAKE_LATEST = {
    "SLORA001": {"temperatura": 27.3, "rssi": -82, "snr": 8.2, "timestamp": "2026-05-26T10:00:00Z"},
    "SLORA002": {"temperatura": 14.1, "rssi": -79, "snr": 9.1, "timestamp": "2026-05-26T10:00:00Z"}
}


@pytest.fixture
def client():
    with patch("main.load_config", return_value=FAKE_CFG), \
         patch("main.get_all_latest", return_value=FAKE_LATEST):
        from main import app
        return TestClient(app)


def test_status_returns_all_nodes(client):
    resp = client.get("/api/status")
    assert resp.status_code == 200
    data = resp.json()
    assert "SLORA001" in data
    assert data["SLORA001"]["temperatura"] == 27.3


def test_historial_api_returns_list(client):
    fake_history = [{"time": "2026-05-26T09:00:00Z", "temperatura": 26.5, "rssi": -81, "snr": 8.0}]
    with patch("main.get_history", return_value=fake_history):
        resp = client.get("/api/historial/SLORA001?horas=2")
    assert resp.status_code == 200
    assert isinstance(resp.json(), list)
    assert resp.json()[0]["temperatura"] == 26.5


def test_historial_api_invalid_node(client):
    with patch("main.get_history", return_value=[]):
        resp = client.get("/api/historial/NODO_INEXISTENTE?horas=2")
    assert resp.status_code == 200
    assert resp.json() == []


def test_root_returns_html(client):
    resp = client.get("/")
    assert resp.status_code == 200
    assert "text/html" in resp.headers["content-type"]
```

- [ ] **Step 4.2: Verificar que los tests fallan**

```bash
python3 -m pytest tests/test_api.py -v
```

Salida esperada: `ERROR ... ModuleNotFoundError: No module named 'main'`

- [ ] **Step 4.3: Implementar `main.py`**

```python
import json
import asyncio
import time
import logging
from pathlib import Path

from fastapi import FastAPI, Request
from fastapi.responses import HTMLResponse
from fastapi.staticfiles import StaticFiles
from fastapi.templating import Jinja2Templates

from influx import get_latest, get_history
from alerts import AlertEngine

logging.basicConfig(level=logging.INFO, format="%(asctime)s [%(levelname)s] %(message)s")
log = logging.getLogger("dashboard")

BASE = Path(__file__).parent


def load_config() -> dict:
    with open(BASE / "config.json") as f:
        return json.load(f)


def get_all_latest(cfg: dict) -> dict:
    result = {}
    for nodo_id in cfg["nodos"]:
        data = get_latest(nodo_id, cfg)
        result[nodo_id] = data
    return result


app = FastAPI(title="DATASERV HVAC Dashboard")
app.mount("/static", StaticFiles(directory=BASE / "static"), name="static")
templates = Jinja2Templates(directory=BASE / "templates")

_cfg = None
_engine = None


@app.on_event("startup")
async def startup():
    global _cfg, _engine
    _cfg = load_config()
    _engine = AlertEngine(_cfg)
    asyncio.create_task(_alert_loop())
    log.info("Dashboard iniciado. Alertas cada %ds", _cfg["alertas"]["intervalo_seg"])


async def _alert_loop():
    while True:
        try:
            ts = time.time()
            latest = get_all_latest(_cfg)
            for nodo_id, data in latest.items():
                if data:
                    _engine.evaluate(nodo_id, data, ts)
            _engine.check_timeouts(ts)
        except Exception as e:
            log.error("Error en alert loop: %s", e)
        await asyncio.sleep(_cfg["alertas"]["intervalo_seg"])


@app.get("/", response_class=HTMLResponse)
async def index(request: Request):
    latest = get_all_latest(_cfg)
    nodos_cfg = _cfg["nodos"]
    alertas_activas = [
        {"nodo_id": nid, "nombre": nodos_cfg[nid]["nombre"], "alerts": list(alerts)}
        for nid, alerts in _engine._active.items()
        if alerts
    ]
    return templates.TemplateResponse("index.html", {
        "request": request,
        "nodos": latest,
        "nodos_cfg": nodos_cfg,
        "alertas_activas": alertas_activas,
    })


@app.get("/historial", response_class=HTMLResponse)
async def historial(request: Request):
    nodos_cfg = _cfg["nodos"]
    return templates.TemplateResponse("historial.html", {
        "request": request,
        "nodos_cfg": nodos_cfg,
    })


@app.get("/api/status")
async def api_status():
    return get_all_latest(_cfg)


@app.get("/api/historial/{nodo_id}")
async def api_historial(nodo_id: str, horas: int = 2):
    return get_history(nodo_id, horas, _cfg)
```

- [ ] **Step 4.4: Verificar que los tests pasan**

```bash
python3 -m pytest tests/test_api.py -v
```

Salida esperada:
```
PASSED tests/test_api.py::test_status_returns_all_nodes
PASSED tests/test_api.py::test_historial_api_returns_list
PASSED tests/test_api.py::test_historial_api_invalid_node
PASSED tests/test_api.py::test_root_returns_html
4 passed
```

- [ ] **Step 4.5: Correr todos los tests juntos**

```bash
python3 -m pytest tests/ -v
```

Salida esperada: `14 passed`

---

## Task 5: Estilos HMI Dark (`static/style.css`)

**Files:**
- Create: `jetson/dashboard/static/style.css`

- [ ] **Step 5.1: Crear `static/style.css`**

```css
:root {
  --bg-main:    #2b2b3b;
  --bg-card:    #1e1e2e;
  --bg-alert:   #2d1e1e;
  --accent:     #64ffda;
  --danger:     #ff5252;
  --text:       #e0e0e0;
  --text-muted: #888;
  --border:     #3a3a5c;
}

* { box-sizing: border-box; margin: 0; padding: 0; }

body {
  background: var(--bg-main);
  color: var(--text);
  font-family: 'Courier New', monospace;
  min-height: 100vh;
}

header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  padding: 12px 24px;
  background: var(--bg-card);
  border-bottom: 1px solid var(--border);
}

header h1 { font-size: 16px; color: var(--accent); letter-spacing: 2px; }
header .subtitle { font-size: 11px; color: var(--text-muted); }

.alert-banner {
  background: var(--bg-alert);
  border-bottom: 2px solid var(--danger);
  padding: 8px 24px;
  font-size: 13px;
  color: var(--danger);
}

main { padding: 20px 24px; }

.nodes-grid {
  display: grid;
  grid-template-columns: repeat(5, 1fr);
  gap: 12px;
  margin-bottom: 24px;
}

@media (max-width: 900px) {
  .nodes-grid { grid-template-columns: repeat(2, 1fr); }
}

.node-card {
  background: var(--bg-card);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 14px;
  text-align: center;
  transition: border-color 0.3s;
}

.node-card.alert  { border-color: var(--danger); background: var(--bg-alert); }
.node-card.offline { border-color: #444; opacity: 0.5; }

.led {
  width: 12px; height: 12px;
  border-radius: 50%;
  margin: 0 auto 8px;
  background: #444;
}
.led.ok      { background: #00e676; box-shadow: 0 0 8px #00e676; }
.led.alert   { background: var(--danger); box-shadow: 0 0 10px var(--danger);
               animation: pulse 1s ease-in-out infinite; }
.led.offline { background: #444; }

@keyframes pulse {
  0%, 100% { box-shadow: 0 0 6px var(--danger); }
  50%       { box-shadow: 0 0 16px var(--danger); }
}

.node-id    { font-size: 10px; color: var(--text-muted); font-weight: 700; }
.node-name  { font-size: 10px; color: var(--text-muted); margin-bottom: 6px; }
.node-temp  { font-size: 26px; font-weight: 700; color: var(--text); margin: 4px 0; }
.node-temp.alert   { color: var(--danger); }
.node-temp.offline { color: #555; }
.node-signal { font-size: 11px; color: var(--accent); margin-top: 6px; }
.node-status { font-size: 10px; margin-top: 4px; }
.node-status.ok      { color: #00e676; }
.node-status.alert   { color: var(--danger); }
.node-status.offline { color: #555; }

.chart-container {
  background: var(--bg-card);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 16px;
}

.chart-container h2 {
  font-size: 11px;
  color: var(--accent);
  letter-spacing: 1px;
  margin-bottom: 12px;
}

.chart-wrapper { position: relative; height: 200px; }

nav a {
  color: var(--accent);
  text-decoration: none;
  font-size: 13px;
  margin-left: 20px;
}
nav a:hover { text-decoration: underline; }

/* Historial page */
.controls {
  display: flex; gap: 12px; margin-bottom: 20px; flex-wrap: wrap;
}

select {
  background: var(--bg-card);
  color: var(--text);
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 6px 12px;
  font-family: inherit;
  font-size: 13px;
  cursor: pointer;
}

.stats-table {
  width: 100%;
  border-collapse: collapse;
  margin-top: 20px;
  font-size: 13px;
}

.stats-table th {
  background: var(--bg-card);
  color: var(--accent);
  padding: 8px 12px;
  text-align: left;
  border: 1px solid var(--border);
  letter-spacing: 1px;
  font-size: 11px;
}

.stats-table td {
  padding: 7px 12px;
  border: 1px solid var(--border);
  color: var(--text);
}

.stats-table tr:nth-child(even) td { background: #252535; }
```

---

## Task 6: Template dashboard principal (`templates/index.html`)

**Files:**
- Create: `jetson/dashboard/templates/index.html`

- [ ] **Step 6.1: Crear `templates/index.html`**

```html
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>DATASERV HVAC</title>
  <link rel="stylesheet" href="/static/style.css">
  <script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js"></script>
</head>
<body>

<header>
  <div>
    <h1>■ DATASERV HVAC CONTROL</h1>
    <div class="subtitle" id="last-update">Cargando...</div>
  </div>
  <nav>
    <a href="/historial">Ver historial →</a>
  </nav>
</header>

{% if alertas_activas %}
<div class="alert-banner">
  ⚠️ ALERTAS ACTIVAS:
  {% for a in alertas_activas %}
    {{ a.nodo_id }} {{ a.nombre }} ({{ a.alerts | join(', ') }}){% if not loop.last %} · {% endif %}
  {% endfor %}
</div>
{% endif %}

<main>
  <div class="nodes-grid" id="nodes-grid">
    {% for nodo_id, cfg in nodos_cfg.items() %}
      {% set data = nodos[nodo_id] %}
      {% set is_offline = data is none %}
      {% set has_alert = nodo_id in alertas_activas | map(attribute='nodo_id') | list %}
      <div class="node-card {% if is_offline %}offline{% elif has_alert %}alert{% endif %}"
           id="card-{{ nodo_id }}">
        <div class="led {% if is_offline %}offline{% elif has_alert %}alert{% else %}ok{% endif %}"
             id="led-{{ nodo_id }}"></div>
        <div class="node-id">{{ nodo_id }}</div>
        <div class="node-name">{{ cfg.nombre }}</div>
        <div class="node-temp {% if is_offline %}offline{% elif has_alert %}alert{% endif %}"
             id="temp-{{ nodo_id }}">
          {% if is_offline %}--.-{% else %}{{ "%.1f"|format(data.temperatura) }}{% endif %}
        </div>
        <div style="font-size:10px;color:#64ffda">°C</div>
        {% if not is_offline %}
        <div class="node-signal" id="signal-{{ nodo_id }}">
          {{ data.rssi }} dBm · {{ "%.1f"|format(data.snr) }} dB
        </div>
        {% endif %}
        <div class="node-status {% if is_offline %}offline{% elif has_alert %}alert{% else %}ok{% endif %}"
             id="status-{{ nodo_id }}">
          {% if is_offline %}⊘ OFFLINE{% elif has_alert %}⚠ ALERTA{% else %}● NORMAL{% endif %}
        </div>
      </div>
    {% endfor %}
  </div>

  <div class="chart-container">
    <h2>TENDENCIA TEMPERATURA — ÚLTIMAS 2 HORAS</h2>
    <div class="chart-wrapper">
      <canvas id="tempChart"></canvas>
    </div>
  </div>
</main>

<script>
const NODO_COLORS = {
  SLORA001: '#64ffda', SLORA002: '#7eb8f7',
  SLORA003: '#c792ea', SLORA004: '#ff5252', SLORA005: '#ffcb6b'
};
const NODOS = {{ nodos_cfg.keys() | list | tojson }};

// Inicializar Chart.js
const ctx = document.getElementById('tempChart').getContext('2d');
const chart = new Chart(ctx, {
  type: 'line',
  data: {
    labels: [],
    datasets: NODOS.map(id => ({
      label: id,
      data: [],
      borderColor: NODO_COLORS[id] || '#ffffff',
      backgroundColor: (NODO_COLORS[id] || '#ffffff') + '22',
      borderWidth: 1.5,
      pointRadius: 0,
      tension: 0.3,
      fill: false
    }))
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    plugins: { legend: { labels: { color: '#888', font: { size: 11 } } } },
    scales: {
      x: { ticks: { color: '#555', maxTicksLimit: 8 }, grid: { color: '#333' } },
      y: { ticks: { color: '#888' }, grid: { color: '#333' } }
    }
  }
});

async function loadHistory() {
  const histories = await Promise.all(
    NODOS.map(id => fetch(`/api/historial/${id}?horas=2`).then(r => r.json()))
  );
  const labels = histories[0].map(p => p.time.substring(11, 16));
  chart.data.labels = labels;
  histories.forEach((hist, i) => {
    chart.data.datasets[i].data = hist.map(p => p.temperatura);
  });
  chart.update();
}

async function refreshStatus() {
  try {
    const data = await fetch('/api/status').then(r => r.json());
    const now = new Date().toLocaleTimeString('es-MX');
    document.getElementById('last-update').textContent = `Última actualización: ${now}`;
    for (const [nodo_id, d] of Object.entries(data)) {
      if (!d) continue;
      const tempEl = document.getElementById(`temp-${nodo_id}`);
      const signalEl = document.getElementById(`signal-${nodo_id}`);
      if (tempEl) tempEl.textContent = d.temperatura.toFixed(1);
      if (signalEl) signalEl.textContent = `${d.rssi} dBm · ${d.snr.toFixed(1)} dB`;
    }
  } catch(e) { console.error('Error refreshing:', e); }
}

loadHistory();
refreshStatus();
setInterval(refreshStatus, 30000);
setInterval(loadHistory, 120000);
</script>
</body>
</html>
```

---

## Task 7: Template historial (`templates/historial.html`)

**Files:**
- Create: `jetson/dashboard/templates/historial.html`

- [ ] **Step 7.1: Crear `templates/historial.html`**

```html
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>DATASERV — Historial</title>
  <link rel="stylesheet" href="/static/style.css">
  <script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js"></script>
</head>
<body>

<header>
  <div>
    <h1>■ DATASERV — HISTORIAL</h1>
    <div class="subtitle" id="chart-subtitle">Selecciona nodo y rango</div>
  </div>
  <nav>
    <a href="/">← Dashboard</a>
  </nav>
</header>

<main>
  <div class="controls">
    <select id="sel-nodo">
      {% for nodo_id, cfg in nodos_cfg.items() %}
        <option value="{{ nodo_id }}">{{ nodo_id }} — {{ cfg.nombre }}</option>
      {% endfor %}
    </select>
    <select id="sel-horas">
      <option value="1">Última 1 hora</option>
      <option value="6">Últimas 6 horas</option>
      <option value="24" selected>Últimas 24 horas</option>
      <option value="168">Últimos 7 días</option>
    </select>
  </div>

  <div class="chart-container">
    <h2>TEMPERATURA</h2>
    <div class="chart-wrapper">
      <canvas id="tempChart"></canvas>
    </div>
  </div>

  <table class="stats-table" id="stats-table">
    <thead>
      <tr>
        <th>Nodo</th><th>Mín °C</th><th>Máx °C</th><th>Promedio °C</th>
        <th>RSSI Promedio</th><th>SNR Promedio</th><th>Lecturas</th>
      </tr>
    </thead>
    <tbody id="stats-body">
      <tr><td colspan="7" style="text-align:center;color:#555">Cargando...</td></tr>
    </tbody>
  </table>
</main>

<script>
const ctx = document.getElementById('tempChart').getContext('2d');
const chart = new Chart(ctx, {
  type: 'line',
  data: { labels: [], datasets: [
    { label: 'Temperatura °C', data: [], borderColor: '#64ffda', borderWidth: 2,
      pointRadius: 0, tension: 0.3, fill: true,
      backgroundColor: '#64ffda22', yAxisID: 'yTemp' },
    { label: 'RSSI dBm', data: [], borderColor: '#ff5252', borderWidth: 1,
      borderDash: [4,4], pointRadius: 0, tension: 0.2, fill: false, yAxisID: 'yRssi' }
  ]},
  options: {
    responsive: true, maintainAspectRatio: false,
    plugins: { legend: { labels: { color: '#888', font: { size: 11 } } } },
    scales: {
      x:     { ticks: { color: '#555', maxTicksLimit: 10 }, grid: { color: '#333' } },
      yTemp: { position: 'left',  ticks: { color: '#64ffda' }, grid: { color: '#333' } },
      yRssi: { position: 'right', ticks: { color: '#ff5252' }, grid: { drawOnChartArea: false } }
    }
  }
});

function calcStats(hist) {
  if (!hist.length) return null;
  const temps = hist.map(p => p.temperatura).filter(v => v != null);
  const rssis = hist.map(p => p.rssi).filter(v => v != null);
  const snrs  = hist.map(p => p.snr).filter(v => v != null);
  const avg = arr => arr.reduce((a, b) => a + b, 0) / arr.length;
  return {
    min:  Math.min(...temps).toFixed(1),
    max:  Math.max(...temps).toFixed(1),
    avg:  avg(temps).toFixed(1),
    rssi: avg(rssis).toFixed(0),
    snr:  avg(snrs).toFixed(1),
    n:    temps.length
  };
}

async function load() {
  const nodo = document.getElementById('sel-nodo').value;
  const horas = document.getElementById('sel-horas').value;
  document.getElementById('chart-subtitle').textContent = `${nodo} — últimas ${horas}h`;

  const hist = await fetch(`/api/historial/${nodo}?horas=${horas}`).then(r => r.json());

  const step = Math.max(1, Math.floor(hist.length / 60));
  const sampled = hist.filter((_, i) => i % step === 0);

  chart.data.labels = sampled.map(p => p.time.substring(11, 16));
  chart.data.datasets[0].data = sampled.map(p => p.temperatura);
  chart.data.datasets[1].data = sampled.map(p => p.rssi);
  chart.update();

  const stats = calcStats(hist);
  const tbody = document.getElementById('stats-body');
  if (stats) {
    tbody.innerHTML = `<tr>
      <td>${nodo}</td><td>${stats.min}</td><td>${stats.max}</td><td>${stats.avg}</td>
      <td>${stats.rssi} dBm</td><td>${stats.snr} dB</td><td>${stats.n}</td>
    </tr>`;
  } else {
    tbody.innerHTML = '<tr><td colspan="7" style="text-align:center;color:#555">Sin datos</td></tr>';
  }
}

document.getElementById('sel-nodo').addEventListener('change', load);
document.getElementById('sel-horas').addEventListener('change', load);
load();
</script>
</body>
</html>
```

---

## Task 8: Servicio systemd

**Files:**
- Create: `jetson/dashboard/dataserv-dashboard.service`

- [ ] **Step 8.1: Crear `dataserv-dashboard.service`**

```ini
[Unit]
Description=DATASERV HVAC Dashboard
After=network.target

[Service]
Type=simple
User=dataserv
WorkingDirectory=/data/dashboard
ExecStart=/usr/bin/python3 -m uvicorn main:app --host 0.0.0.0 --port 8000
Restart=on-failure
RestartSec=10
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
```

---

## Task 9: Deploy en Jetson Nano

- [ ] **Step 9.1: Copiar archivos al Jetson**

Desde tu máquina de desarrollo (o directamente en el Jetson si editas ahí):

```bash
# Estructura final en Jetson
/data/dashboard/
├── main.py
├── influx.py
├── alerts.py
├── config.json          # Editar con credenciales SMTP reales
├── requirements.txt
├── templates/
│   ├── index.html
│   └── historial.html
├── static/
│   └── style.css
└── dataserv-dashboard.service
```

- [ ] **Step 9.2: Instalar dependencias**

```bash
cd /data/dashboard
pip3 install -r requirements.txt
```

- [ ] **Step 9.3: Editar `config.json` con credenciales reales**

Reemplazar en `config.json`:
```json
"smtp_host": "mail.TUDOMINIO.com",
"user":      "alertas@TUDOMINIO.com",
"password":  "TU_PASSWORD_REAL",
"to":        ["gsalinasrdz@gmail.com"]
```

- [ ] **Step 9.4: Probar manualmente antes de instalar como servicio**

```bash
cd /data/dashboard
python3 -m uvicorn main:app --host 0.0.0.0 --port 8000
```

Abrir en browser: `http://<IP-JETSON>:8000`
Verificar: 5 cards de nodos, gráfica carga, `/api/status` devuelve JSON.

- [ ] **Step 9.5: Activar Tailscale Funnel**

```bash
tailscale funnel 8000
```

Salida esperada:
```
Available on the internet:
https://jetson.tu-tailnet.ts.net/
```

- [ ] **Step 9.6: Registrar e iniciar servicio systemd**

```bash
sudo cp /data/dashboard/dataserv-dashboard.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable dataserv-dashboard
sudo systemctl start dataserv-dashboard
sudo systemctl status dataserv-dashboard
```

Salida esperada: `Active: active (running)`

- [ ] **Step 9.7: Verificar acceso público**

Abrir en browser desde cualquier dispositivo:
```
https://jetson.tu-tailnet.ts.net
```

Verificar: dashboard carga con estilo HMI Dark, datos de los 5 nodos visibles, gráfica Chart.js funciona.

- [ ] **Step 9.8: Verificar alertas email**

En Jetson:
```bash
sudo journalctl -u dataserv-dashboard -f
```

Temporalmente cambiar un umbral en `config.json` a un valor que el nodo actual supere, guardar, reiniciar servicio y verificar que llega email a `gsalinasrdz@gmail.com` en menos de 60s.

---

## Resumen de tests

```bash
cd /data/dashboard
python3 -m pytest tests/ -v
# Expected: 14 passed
```

| Test | Cubre |
|---|---|
| `test_influx.py` (4) | Queries InfluxDB, manejo de respuestas vacías |
| `test_alerts.py` (6) | Umbrales, deduplicación, recovery, offline, RSSI |
| `test_api.py` (4) | Rutas FastAPI, status JSON, historial, HTML response |
