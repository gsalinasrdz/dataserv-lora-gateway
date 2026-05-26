import urllib.request, json, sys

url = 'http://localhost:3001/api/login'
passwords = ['dataserv2024', 'admin', 'admin123', 'grafana']

for pw in passwords:
    data = json.dumps({'user': 'admin', 'password': pw}).encode()
    req = urllib.request.Request(url, data=data, headers={'Content-Type': 'application/json'}, method='POST')
    try:
        r = urllib.request.urlopen(req)
        print(f'OK [{pw}] status={r.status}')
    except urllib.error.HTTPError as e:
        print(f'FAIL [{pw}] HTTP {e.code}')
    except Exception as e:
        print(f'ERR [{pw}] {e}')
