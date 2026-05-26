import smtplib
import ssl
from email.mime.text import MIMEText
from email.mime.multipart import MIMEMultipart
import logging

log = logging.getLogger("alerts")


class AlertEngine:
    def __init__(self, cfg: dict):
        self._cfg = cfg
        self._active = {}   # {nodo_id: set}
        self._last_seen = {}   # {nodo_id: float}

    def evaluate(self, nodo_id: str, data: dict, ts: float):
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

        for key in new_alerts - active:
            if key == "temp_alta":
                subj = f"ALERTA DATASERV — {nodo_id} {nombre}: temp_alta {temp}°C (máx {ncfg['temp_max']}°C)"
            elif key == "temp_baja":
                subj = f"ALERTA DATASERV — {nodo_id} {nombre}: temp_baja {temp}°C (mín {ncfg['temp_min']}°C)"
            else:
                subj = f"ALERTA DATASERV — {nodo_id} {nombre}: RSSI bajo {rssi} dBm"
            body = (
                f"Nodo: {nodo_id} — {nombre}\n"
                f"Temperatura: {temp}°C\n"
                f"RSSI: {rssi} dBm · SNR: {data.get('snr', '?')} dB\n"
                f"Rango temp: {ncfg.get('temp_min')}°C a {ncfg.get('temp_max')}°C\n"
            )
            self._send_email(subj, body)

        for key in active - new_alerts - {"offline"}:
            subj = f"RESUELTO DATASERV — {nodo_id} {nombre}: {key} normalizado"
            self._send_email(subj, f"Nodo {nodo_id} volvió a rango normal.\nTemp: {temp}°C · RSSI: {rssi} dBm")

        if "offline" in active:
            active.discard("offline")
            self._send_email(
                f"RESUELTO DATASERV — {nodo_id} {nombre}: OFFLINE resuelto",
                f"Nodo {nodo_id} volvió a enviar datos.\nTemp: {temp}°C"
            )

        self._active[nodo_id] = new_alerts

    def check_timeouts(self, ts: float):
        for nodo_id, ncfg in self._cfg["nodos"].items():
            timeout_sec = ncfg.get("timeout_min", 5) * 60
            last = self._last_seen.get(nodo_id)
            active = self._active.setdefault(nodo_id, set())
            if last is not None and (ts - last) > timeout_sec and "offline" not in active:
                nombre = ncfg.get("nombre", nodo_id)
                active.add("offline")
                self._send_email(
                    f"ALERTA DATASERV — {nodo_id} {nombre}: OFFLINE (sin datos {int((ts-last)//60)} min)",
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
