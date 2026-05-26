#!/usr/bin/env python3
"""Configura Chronograf con InfluxDB 2.x via token y v1 compat"""
import urllib.request, json, sys

CHRONOGRAF = "http://localhost:8888"
INFLUX_URL  = "http://localhost:8086"
INFLUX_TOKEN = "YxrwKqn7cCod9__Y2Ve-X_93ducomsskAB3X4c48Rdgsdf243WUTe7IHMUXfFBaoy72qev9cUyELkKcvxvQ7Yg=="
INFLUX_ORG   = "dataserv"
INFLUX_BUCKET = "hvac_data"

def req(method, url, data=None, headers=None):
    h = {"Content-Type": "application/json"}
    if headers:
        h.update(headers)
    body = json.dumps(data).encode() if data else None
    r = urllib.request.Request(url, data=body, headers=h, method=method)
    try:
        resp = urllib.request.urlopen(r)
        return resp.status, json.loads(resp.read()) if resp.read else (resp.status, {})
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

def influx(method, path, data=None):
    h = {"Authorization": "Token " + INFLUX_TOKEN, "Content-Type": "application/json"}
    body = json.dumps(data).encode() if data else None
    r = urllib.request.Request(INFLUX_URL + path, data=body, headers=h, method=method)
    try:
        resp = urllib.request.urlopen(r)
        raw = resp.read()
        return resp.status, json.loads(raw) if raw else {}
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

# ── Paso 1: Obtener org ID ────────────────────────────────────────────────────
print("=== Paso 1: InfluxDB org ID ===")
s, r = influx("GET", "/api/v2/orgs")
orgs = r.get("orgs", []) if isinstance(r, dict) else []
org_id = None
for org in orgs:
    if org.get("name") == INFLUX_ORG:
        org_id = org.get("id")
        print("Org: " + INFLUX_ORG + " -> ID: " + org_id)
if not org_id and orgs:
    org_id = orgs[0].get("id")
    print("Usando primer org: " + orgs[0].get("name") + " -> ID: " + org_id)

# ── Paso 2: Verificar/crear DBRP mapping (v1 compat) ─────────────────────────
print("\n=== Paso 2: DBRP mapping (v1 compat) ===")
s, r = influx("GET", "/api/v2/dbrps?org=" + INFLUX_ORG)
dbrps = r.get("content", []) if isinstance(r, dict) else []
print("DBRPs existentes: " + str(len(dbrps)))

# Crear mapping hvac_data -> hvac_data/autogen si no existe
mapping_exists = any(d.get("database") == INFLUX_BUCKET for d in dbrps)
if not mapping_exists:
    s2, r2 = influx("POST", "/api/v2/dbrps", {
        "org": INFLUX_ORG, "orgID": org_id,
        "bucketID": None,
        "database": INFLUX_BUCKET,
        "retention_policy": "autogen",
        "default": True
    })
    print("Crear DBRP: " + str(s2) + " " + str(r2)[:100])
else:
    print("DBRP hvac_data ya existe")

# ── Paso 3: Crear usuario v1 auth para Chronograf ────────────────────────────
print("\n=== Paso 3: InfluxDB v1 auth user ===")
V1_USER = "chronograf"
V1_PASS = "dataserv2024"

s3, r3 = influx("POST", "/api/v2/authorizations", {
    "orgID": org_id,
    "description": "Chronograf v1 compat user",
    "permissions": [
        {"action": "read",  "resource": {"type": "buckets", "orgID": org_id}},
        {"action": "write", "resource": {"type": "buckets", "orgID": org_id}},
    ]
})
if s3 in (200, 201) and isinstance(r3, dict):
    new_token = r3.get("token", "")
    print("Token creado para Chronograf: " + new_token[:20] + "...")
    INFLUX_TOKEN = new_token  # usar el nuevo token
    print("Usando token reducido para la conexion")
else:
    print("Auth: " + str(s3) + " " + str(r3)[:80])

# ── Paso 4: Crear source en Chronograf con token ──────────────────────────────
print("\n=== Paso 4: Chronograf source con token ===")
source_v2 = {
    "url": INFLUX_URL,
    "name": "DATASERV-InfluxDB2",
    "type": "influx",
    "username": "dataserv",
    "password": "Token " + INFLUX_TOKEN,
    "sharedSecret": "",
    "metaUrl": "",
    "insecureSkipVerify": False,
    "default": True,
    "telegraf": "telegraf",
    "defaultRP": "autogen",
}

def chronograf_req(method, path, data=None):
    h = {"Content-Type": "application/json"}
    body = json.dumps(data).encode() if data else None
    r = urllib.request.Request(CHRONOGRAF + path, data=body, headers=h, method=method)
    try:
        resp = urllib.request.urlopen(r)
        raw = resp.read()
        return resp.status, json.loads(raw) if raw else {}
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

s4, r4 = chronograf_req("POST", "/chronograf/v1/sources", source_v2)
print("Crear source: " + str(s4))
if s4 in (200, 201) and isinstance(r4, dict):
    src_id = str(r4.get("id", ""))
    print("Source ID: " + src_id)
    s5, r5 = chronograf_req("GET", "/chronograf/v1/sources/" + src_id + "/dbs")
    print("Databases disponibles: " + str(s5))
    if isinstance(r5, dict):
        for db in r5.get("databases", []):
            print("  - " + db.get("name", "?"))
else:
    print("Respuesta: " + str(r4)[:200])

print("\n=== ACCESO ===")
print("Chronograf: http://172.23.108.241:8888")
print("InfluxDB UI: http://172.23.108.241:8086")
