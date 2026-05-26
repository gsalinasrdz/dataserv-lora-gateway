#!/bin/bash
HASH=$(python3 -c "import bcrypt; print(bcrypt.hashpw(b'dataserv2024', bcrypt.gensalt(10)).decode())")
echo "Hash: ${HASH:0:10}..."
sqlite3 /var/lib/grafana/grafana.db "UPDATE user SET password='$HASH', salt='' WHERE login='admin';"
PREVIEW=$(sqlite3 /var/lib/grafana/grafana.db "SELECT substr(password,1,7) FROM user WHERE login='admin';")
echo "DB preview: $PREVIEW..."
echo "Listo"
