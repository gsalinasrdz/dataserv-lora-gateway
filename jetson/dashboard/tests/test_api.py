import pytest
from unittest.mock import patch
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
        with TestClient(app) as c:
            yield c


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
