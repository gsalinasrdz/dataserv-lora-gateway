#!/bin/bash
# Kill ALL grafana processes
for PID in $(ps aux | grep grafana | grep -v grep | awk '{print $2}'); do
    kill -9 $PID 2>/dev/null && echo "Killed PID $PID"
done
sleep 2

# Confirm all dead
RUNNING=$(ps aux | grep grafana | grep -v grep | wc -l)
echo "Grafana processes still running: $RUNNING"

if [ "$RUNNING" -gt 0 ]; then
    echo "ERROR: Could not kill all Grafana processes"
    exit 1
fi

# Delete any lock/WAL files
rm -f /var/lib/grafana/grafana.db-wal
rm -f /var/lib/grafana/grafana.db-shm

echo "DB files after kill:"
ls -la /var/lib/grafana/grafana.db* 2>/dev/null || echo "  (none)"

# Start single Grafana instance with env password
export GF_SECURITY_ADMIN_PASSWORD=dataserv2024
export GF_SECURITY_ADMIN_USER=admin
nohup /usr/share/grafana/bin/grafana server \
  --config=/etc/grafana/grafana.ini \
  --homepath=/usr/share/grafana \
  cfg:default.paths.data=/var/lib/grafana \
  cfg:default.paths.logs=/var/log/grafana \
  cfg:default.paths.plugins=/var/lib/grafana/plugins \
  cfg:default.paths.provisioning=/etc/grafana/provisioning \
  > /var/log/grafana/grafana.log 2>&1 &

echo "Started Grafana PID: $!"
echo "Waiting 18s for initialization..."
sleep 18

# Test login
RESULT=$(python3 -c "
import urllib.request, json
def login(pw):
    data = json.dumps({'user':'admin','password':pw}).encode()
    req = urllib.request.Request('http://localhost:3001/api/login', data=data, headers={'Content-Type':'application/json'}, method='POST')
    try:
        r = urllib.request.urlopen(req)
        return r.status
    except urllib.error.HTTPError as e:
        return e.code

print('dataserv2024:', login('dataserv2024'))
print('admin:', login('admin'))
")
echo "$RESULT"

# Final DB state
echo "DB password preview:"
sqlite3 /var/lib/grafana/grafana.db "SELECT login, substr(password,1,12), length(password), salt, rands FROM user;" 2>/dev/null
