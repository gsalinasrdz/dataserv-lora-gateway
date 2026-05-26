#!/bin/bash
PID=$(ps aux | grep 'grafana server' | grep -v grep | awk '{print $2}' | head -1)
echo "Grafana PID: $PID"

# What DB files does it have open?
echo "=== DB files open ==="
ls -la /proc/$PID/fd 2>/dev/null | grep -i grafana

# What's the response time on login?
echo "=== Login timing ==="
START=$(date +%s%N)
python3 -c "
import urllib.request, json
data = json.dumps({'user':'admin','password':'dataserv2024'}).encode()
req = urllib.request.Request('http://localhost:3001/api/login', data=data, headers={'Content-Type':'application/json'}, method='POST')
try:
    r = urllib.request.urlopen(req)
    print('OK ' + str(r.status))
except urllib.error.HTTPError as e:
    print('FAIL ' + str(e.code))
"
END=$(date +%s%N)
echo "Duration: $(( (END - START) / 1000000 ))ms"

# Check if there's a GF_AUTH_ env var blocking basic auth
echo "=== Grafana env vars ==="
cat /proc/$PID/environ 2>/dev/null | tr '\0' '\n' | grep -i "GF_" || echo "No GF_ env vars visible"
