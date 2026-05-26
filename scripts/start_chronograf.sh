#!/bin/bash
pkill -f chronograf 2>/dev/null
sleep 1

nohup chronograf \
  --influxdb-url=http://localhost:8086 \
  --port=8888 \
  > /var/log/chronograf.log 2>&1 &

sleep 3
STATUS=$(python3 -c "
import urllib.request
try:
    r = urllib.request.urlopen('http://localhost:8888')
    print('OK ' + str(r.status))
except Exception as e:
    print('ERR ' + str(e))
")
echo "Chronograf: $STATUS"
echo "URL: http://172.23.108.241:8888"
