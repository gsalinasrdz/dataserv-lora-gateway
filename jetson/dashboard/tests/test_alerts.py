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
        engine.evaluate("SLORA001", {"temperatura": 25.0, "rssi": -80, "snr": 8.0}, ts=0)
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
