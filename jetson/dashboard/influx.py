import json
import urllib.request
import urllib.parse
from typing import Optional


def _query(q: str, cfg: dict) -> dict:
    base = cfg["influxdb"]["url"]
    db = cfg["influxdb"]["db"]
    url = f"{base}/query?db={urllib.parse.quote(db)}&q={urllib.parse.quote(q)}"
    with urllib.request.urlopen(url, timeout=5) as resp:
        return json.loads(resp.read().decode())


def get_latest(nodo_id: str, cfg: dict) -> Optional[dict]:
    """Retorna ultimo valor del nodo o None si no hay datos."""
    q = (
        f'SELECT last("temperatura"), last("rssi"), last("snr") '
        f'FROM "sensor" WHERE "nodo_id"=\'{nodo_id}\''
    )
    data = _query(q, cfg)
    try:
        series = data["results"][0]["series"][0]
        vals = series["values"][0]
        # InfluxDB v1 devuelve: [time, last, last_1, last_2] en orden posicional
        return {
            "temperatura": vals[1],
            "rssi":        vals[2],
            "snr":         vals[3],
            "timestamp":   vals[0],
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
        # InfluxDB v1 devuelve: [time, mean, mean_1, mean_2] en orden posicional
        return [
            {
                "time":        v[0],
                "temperatura": v[1],
                "rssi":        v[2],
                "snr":         v[3],
            }
            for v in series["values"]
            if v[1] is not None
        ]
    except (KeyError, IndexError):
        return []
