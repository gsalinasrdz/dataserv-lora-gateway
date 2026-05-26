#!/bin/bash
set -e

# 1. Kill Grafana
pkill -f grafana-server 2>/dev/null || true
sleep 2

# 2. Remove both DBs so Grafana creates fresh ones with admin/admin
rm -f /var/lib/grafana/grafana.db
rm -f /usr/share/grafana/data/grafana.db

# 3. Start Grafana
nohup /usr/share/grafana/bin/grafana server \
  --config=/etc/grafana/grafana.ini \
  --homepath=/usr/share/grafana \
  cfg:default.paths.data=/var/lib/grafana \
  cfg:default.paths.logs=/var/log/grafana \
  cfg:default.paths.plugins=/var/lib/grafana/plugins \
  cfg:default.paths.provisioning=/etc/grafana/provisioning \
  > /var/log/grafana/grafana.log 2>&1 &

echo "Waiting for Grafana to initialize..."
sleep 10

# 4. Login with admin/admin
RESULT=$(python3 -c "
import urllib.request, json
data = json.dumps({'user':'admin','password':'admin'}).encode()
req = urllib.request.Request(
  'http://localhost:3001/api/login',
  data=data, headers={'Content-Type':'application/json'}, method='POST')
try:
    r = urllib.request.urlopen(req)
    print('LOGIN_OK', r.status)
except urllib.error.HTTPError as e:
    print('LOGIN_FAIL', e.code)
")
echo "Step 1 - Login admin/admin: $RESULT"

if echo "$RESULT" | grep -q "LOGIN_OK"; then
  # 5. Change password to dataserv2024
  CHANGE=$(python3 -c "
import urllib.request, json, base64
auth = base64.b64encode(b'admin:admin').decode()
data = json.dumps({'oldPassword':'admin','newPassword':'dataserv2024','confirmNew':'dataserv2024'}).encode()
req = urllib.request.Request(
  'http://localhost:3001/api/user/password',
  data=data,
  headers={'Content-Type':'application/json', 'Authorization': 'Basic ' + auth},
  method='PUT')
try:
    r = urllib.request.urlopen(req)
    print('CHANGE_OK', r.status)
except urllib.error.HTTPError as e:
    print('CHANGE_FAIL', e.code, e.read().decode())
")
  echo "Step 2 - Change password: $CHANGE"

  # 6. Verify new password works
  VERIFY=$(python3 -c "
import urllib.request, json
data = json.dumps({'user':'admin','password':'dataserv2024'}).encode()
req = urllib.request.Request(
  'http://localhost:3001/api/login',
  data=data, headers={'Content-Type':'application/json'}, method='POST')
try:
    r = urllib.request.urlopen(req)
    print('VERIFY_OK', r.status)
except urllib.error.HTTPError as e:
    print('VERIFY_FAIL', e.code)
")
  echo "Step 3 - Verify dataserv2024: $VERIFY"
else
  echo "ERROR: Could not login with admin/admin. Check grafana.log"
  tail -20 /var/log/grafana/grafana.log
fi
