#!/bin/bash
echo "=== InfluxDB proceso activo ==="
ps aux | grep influxd | grep -v grep

echo ""
echo "=== Data path del proceso ==="
PID=$(ps aux | grep influxd | grep -v grep | awk '{print $2}' | head -1)
if [ -n "$PID" ]; then
    cat /proc/$PID/cmdline 2>/dev/null | tr '\0' ' '
    echo ""
    echo "Archivos abiertos por PID $PID:"
    ls -la /proc/$PID/fd 2>/dev/null | grep -E "bolt|influx|db" | head -10
fi

echo ""
echo "=== Test token actual ==="
python3 -c "
import urllib.request, json
TOKEN = 'YxrwKqn7cCod9__Y2Ve-X_93ducomsskAB3X4c48Rdgsdf243WUTe7IHMUXfFBaoy72qev9cUyELkKcvxvQ7Yg=='
req = urllib.request.Request('http://localhost:8086/api/v2/orgs',
    headers={'Authorization': 'Token ' + TOKEN})
try:
    r = urllib.request.urlopen(req)
    data = json.loads(r.read())
    for org in data.get('orgs', []):
        print('ORG OK: ' + org.get('name','?') + ' id=' + org.get('id','?'))
except urllib.error.HTTPError as e:
    print('TOKEN INVALIDO: ' + str(e.code))
    # Intentar sin auth para ver si hay setup pendiente
    try:
        r2 = urllib.request.urlopen('http://localhost:8086/api/v2/setup')
        print('Setup pendiente: ' + r2.read().decode()[:80])
    except:
        pass
"
