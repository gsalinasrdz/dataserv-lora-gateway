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
