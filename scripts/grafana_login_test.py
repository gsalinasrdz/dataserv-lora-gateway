#!/usr/bin/env python3
import urllib.request, json, base64, sys

def req(method, url, data=None, auth=None):
    h = {'Content-Type': 'application/json'}
    if auth:
        h['Authorization'] = 'Basic ' + base64.b64encode(auth.encode()).decode()
    r = urllib.request.Request(
        url,
        data=json.dumps(data).encode() if data else None,
        headers=h,
        method=method
    )
    try:
        resp = urllib.request.urlopen(r)
        return resp.status, json.loads(resp.read())
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()

base = 'http://localhost:3001'

# Intento 1: dataserv2024 directo (GF_SECURITY_ADMIN_PASSWORD)
s, r = req('POST', base + '/api/login', {'user': 'admin', 'password': 'dataserv2024'})
print('Login dataserv2024: ' + str(s))

if s == 200:
    s2, r2 = req('GET', base + '/api/user', auth='admin:dataserv2024')
    login = r2.get('login', '?') if isinstance(r2, dict) else '?'
    print('ACCESO OK - usuario: ' + login)
    sys.exit(0)

# Intento 2: admin/admin (default Grafana)
s3, r3 = req('POST', base + '/api/login', {'user': 'admin', 'password': 'admin'})
print('Login admin/admin: ' + str(s3))

if s3 == 200:
    s4, r4 = req('PUT', base + '/api/user/password',
        {'oldPassword': 'admin', 'newPassword': 'dataserv2024', 'confirmNew': 'dataserv2024'},
        auth='admin:admin')
    print('Cambio password: ' + str(s4) + ' ' + str(r4))
    s5, _ = req('POST', base + '/api/login', {'user': 'admin', 'password': 'dataserv2024'})
    print('Verify dataserv2024: ' + str(s5))
    if s5 == 200:
        print('EXITO - Grafana accesible con admin/dataserv2024')
else:
    print('ERROR: ninguna contrasena funciona')
    print('Respuesta: ' + str(r3))
