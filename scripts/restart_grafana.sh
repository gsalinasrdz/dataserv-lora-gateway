#!/bin/bash
sudo pkill -f grafana-server 2>/dev/null
sleep 2
sudo grafana-server \
  --config=/etc/grafana/grafana.ini \
  --homepath=/usr/share/grafana \
  cfg:default.paths.data=/var/lib/grafana \
  cfg:default.paths.logs=/var/log/grafana \
  cfg:default.paths.plugins=/var/lib/grafana/plugins \
  cfg:default.paths.provisioning=/etc/grafana/provisioning \
  > /var/log/grafana/grafana.log 2>&1 &
sleep 6
CODE=$(curl -s -o /dev/null -w '%{http_code}' -X POST http://localhost:3001/api/login \
  -H 'Content-Type: application/json' \
  -d '{"user":"admin","password":"dataserv2024"}')
echo "Login status: $CODE"
