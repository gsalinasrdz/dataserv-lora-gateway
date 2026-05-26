#!/bin/bash
echo "=== Parando influxd actual ==="
sudo pkill -f influxd 2>/dev/null
sleep 3
RUNNING=$(ps aux | grep influxd | grep -v grep | wc -l)
echo "Procesos influxd restantes: $RUNNING"

echo ""
echo "=== Verificando data path ==="
BOLT_PATH="/home/memowinlinux/dataserv-lora-gateway/influxdb-data/influxd.bolt"
ENGINE_PATH="/home/memowinlinux/dataserv-lora-gateway/influxdb-data/engine"

if [ -f "$BOLT_PATH" ]; then
    echo "bolt OK: $BOLT_PATH ($(stat -c%s $BOLT_PATH) bytes)"
else
    echo "ERROR: bolt no encontrado en $BOLT_PATH"
    exit 1
fi

if [ -d "$ENGINE_PATH" ]; then
    echo "engine OK: $ENGINE_PATH"
else
    echo "WARN: engine dir no encontrado, se creara"
fi

echo ""
echo "=== Iniciando influxd con data path correcto ==="
sudo nohup influxd \
    --bolt-path="$BOLT_PATH" \
    --engine-path="$ENGINE_PATH" \
    > /var/log/influxdb.log 2>&1 &

echo "Esperando 8s..."
sleep 8

echo ""
echo "=== Test health ==="
python3 -c "
import urllib.request
try:
    r = urllib.request.urlopen('http://localhost:8086/health', timeout=5)
    print('Health: ' + r.read().decode()[:100])
except Exception as e:
    print('ERROR health: ' + str(e))
"

echo ""
echo "=== Test token .env ==="
TOKEN=$(grep INFLUX_TOKEN /home/memowinlinux/dataserv-lora-gateway/.env 2>/dev/null | cut -d= -f2 | tr -d '"' | head -1)
if [ -z "$TOKEN" ]; then
    TOKEN="YxrwKqn7cCod9__Y2Ve-X_93ducomsskAB3X4c48Rdgsdf243WUTe7IHMUXfFBaoy72qev9cUyELkKcvxvQ7Yg=="
fi
echo "Token: ${TOKEN:0:20}..."

python3 -c "
import urllib.request, json
TOKEN = '$TOKEN'
req = urllib.request.Request('http://localhost:8086/api/v2/orgs',
    headers={'Authorization': 'Token ' + TOKEN})
try:
    r = urllib.request.urlopen(req, timeout=5)
    data = json.loads(r.read())
    for org in data.get('orgs', []):
        print('ORG OK: ' + org.get('name','?') + ' id=' + org.get('id','?'))
except urllib.error.HTTPError as e:
    print('TOKEN INVALIDO: ' + str(e.code))
    body = e.read().decode()[:100]
    print('Body: ' + body)
    try:
        r2 = urllib.request.urlopen('http://localhost:8086/api/v2/setup', timeout=5)
        print('Setup endpoint: ' + r2.read().decode()[:80])
    except Exception as e2:
        print('Setup check: ' + str(e2))
except Exception as e:
    print('ERROR: ' + str(e))
"

echo ""
echo "=== Buckets ==="
python3 -c "
import urllib.request, json
TOKEN = '$TOKEN'
req = urllib.request.Request('http://localhost:8086/api/v2/buckets',
    headers={'Authorization': 'Token ' + TOKEN})
try:
    r = urllib.request.urlopen(req, timeout=5)
    data = json.loads(r.read())
    for b in data.get('buckets', []):
        if not b.get('name','').startswith('_'):
            print('BUCKET: ' + b.get('name','?'))
except Exception as e:
    print('ERROR: ' + str(e))
"
