#!/bin/bash
# Instala servicio systemd dataserv-anomaly en Jetson Nano
USER_HOME=$(eval echo ~$SUDO_USER)
USER_NAME=${SUDO_USER:-$USER}

echo "Usuario: $USER_NAME"
echo "Home: $USER_HOME"

# Verificar que existe el script
if [ ! -f "$USER_HOME/dataserv-edge/anomaly_detector.py" ]; then
    echo "ERROR: No existe $USER_HOME/dataserv-edge/anomaly_detector.py"
    echo "Ejecuta primero: bash ~/jetson_setup.sh"
    exit 1
fi

# Crear archivo de servicio
cat > /etc/systemd/system/dataserv-anomaly.service << EOF
[Unit]
Description=DATASERV Edge AI Anomaly Detector
After=network.target
Wants=network-online.target

[Service]
Type=simple
User=$USER_NAME
WorkingDirectory=$USER_HOME/dataserv-edge
ExecStart=/usr/bin/python3 $USER_HOME/dataserv-edge/anomaly_detector.py
Restart=always
RestartSec=10
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable dataserv-anomaly
systemctl start dataserv-anomaly
sleep 2
systemctl status dataserv-anomaly --no-pager
