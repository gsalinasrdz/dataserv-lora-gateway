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
    alertas_ids = [a["nodo_id"] for a in alertas_activas]
    return templates.TemplateResponse(request, "index.html", {
        "nodos": latest,
        "nodos_cfg": nodos_cfg,
        "alertas_activas": alertas_activas,
        "alertas_ids": alertas_ids,
    })


@app.get("/historial", response_class=HTMLResponse)
async def historial(request: Request):
    nodos_cfg = _cfg["nodos"]
    return templates.TemplateResponse(request, "historial.html", {
        "nodos_cfg": nodos_cfg,
    })


@app.get("/api/status")
async def api_status():
    return get_all_latest(_cfg)


@app.get("/api/historial/{nodo_id}")
async def api_historial(nodo_id: str, horas: int = 2):
    return get_history(nodo_id, horas, _cfg)
