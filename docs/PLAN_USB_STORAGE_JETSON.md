# Plan de Instalación — USB Storage en Jetson Nano
**Proyecto:** DATASERV LoRa HVAC Gateway  
**Fecha:** 2026-05-13  
**Responsable:** GSALINAS  

---

## Objetivo
Conectar SSD USB 240GB al Jetson Nano, formatearlo, montarlo en `/data`, y migrar
los datos de InfluxDB y Grafana al SSD para persistencia y mejor rendimiento.

---

## Prerequisitos
- Jetson Nano encendido con Ubuntu 18.04
- SSD USB 240GB conectado al puerto USB 3.0 del Jetson (puerto azul)
- Acceso SSH o terminal directo
- Servicios activos: Mosquitto, InfluxDB, Grafana

---

## Paso 1 — Identificar el disco USB

Conectar el SSD y ejecutar:

```bash
lsblk
```

Buscar el dispositivo nuevo, generalmente `/dev/sda` o `/dev/sdb`.
Verificar con:

```bash
sudo fdisk -l /dev/sda
```

Confirmar que es el SSD (240GB) antes de continuar.

---

## Paso 2 — Formatear el SSD (ext4)

> ⚠️ Esto borra todo el contenido del SSD. Solo ejecutar si es disco nuevo o vacío.

```bash
# Crear tabla de particiones GPT
sudo parted /dev/sda --script mklabel gpt

# Crear partición única que ocupe todo el disco
sudo parted /dev/sda --script mkpart primary ext4 0% 100%

# Formatear como ext4
sudo mkfs.ext4 -L DATASERV-DATA /dev/sda1
```

Verificar:
```bash
lsblk -f /dev/sda
```

Debe mostrar `TYPE=ext4` y `LABEL=DATASERV-DATA`.

---

## Paso 3 — Montar el SSD en /data

```bash
# Crear punto de montaje
sudo mkdir -p /data

# Montar temporalmente para verificar
sudo mount /dev/sda1 /data

# Confirmar montaje
df -h /data
```

---

## Paso 4 — Montaje automático en el arranque (fstab)

Obtener el UUID del disco:

```bash
sudo blkid /dev/sda1
```

Copiar el UUID (formato: `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`) y agregar al fstab:

```bash
echo "UUID=<PEGAR-UUID-AQUI>  /data  ext4  defaults,noatime  0  2" | sudo tee -a /etc/fstab
```

Verificar que fstab es correcto:

```bash
sudo mount -a
echo $?   # debe retornar 0
```

---

## Paso 5 — Migrar datos de InfluxDB al SSD

```bash
# Detener InfluxDB
sudo systemctl stop influxdb

# Crear directorio en SSD
sudo mkdir -p /data/influxdb

# Copiar datos existentes
sudo cp -a /var/lib/influxdb/. /data/influxdb/

# Ajustar permisos
sudo chown -R influxdb:influxdb /data/influxdb

# Actualizar configuración de InfluxDB
sudo nano /etc/influxdb/influxdb.conf
```

Buscar y modificar la sección `[data]`:

```ini
[data]
  dir = "/data/influxdb/data"
  wal-dir = "/data/influxdb/wal"

[meta]
  dir = "/data/influxdb/meta"
```

Reiniciar y verificar:

```bash
sudo systemctl start influxdb
sudo systemctl status influxdb

# Verificar que la DB dataserv sigue existiendo
curl -s "http://localhost:8086/query?q=SHOW+DATABASES"
```

---

## Paso 6 — Migrar datos de Grafana al SSD

```bash
# Detener Grafana
sudo systemctl stop grafana-server

# Crear directorio en SSD
sudo mkdir -p /data/grafana

# Copiar datos existentes (dashboards, datasources, usuarios)
sudo cp -a /var/lib/grafana/. /data/grafana/

# Ajustar permisos
sudo chown -R grafana:grafana /data/grafana

# Actualizar configuración de Grafana
sudo nano /etc/grafana/grafana.ini
```

Buscar y modificar:

```ini
[paths]
data = /data/grafana
logs = /data/grafana/log
plugins = /data/grafana/plugins
```

Reiniciar y verificar:

```bash
sudo systemctl start grafana-server
sudo systemctl status grafana-server

# Verificar dashboard accesible
curl -s -o /dev/null -w "%{http_code}" http://localhost:3000/api/health
# debe retornar 200
```

---

## Paso 7 — Crear directorio de logs del proyecto en SSD

```bash
sudo mkdir -p /data/dataserv/logs
sudo chown -R dataserv:dataserv /data/dataserv 2>/dev/null || \
  sudo chown -R $USER:$USER /data/dataserv
```

---

## Paso 8 — Verificación final del sistema

```bash
# Ver uso del SSD
df -h /data

# Ver todos los servicios
sudo systemctl status influxdb grafana-server mosquitto

# Prueba end-to-end: consultar último dato en InfluxDB
curl -s "http://localhost:8086/query?db=dataserv&q=SELECT+last(temperatura)+FROM+sensor_data"

# Ver Grafana dashboard
# Abrir navegador: http://192.168.1.66:3000
```

---

## Estructura final en /data

```
/data/
├── influxdb/
│   ├── data/       ← series de tiempo InfluxDB
│   ├── wal/        ← write-ahead log
│   └── meta/       ← metadata y usuarios
├── grafana/
│   ├── grafana.db  ← SQLite con dashboards y config
│   ├── plugins/
│   └── log/
└── dataserv/
    └── logs/       ← logs del proyecto
```

---

## Resumen de comandos (secuencia rápida)

```bash
# 1. Identificar
lsblk

# 2. Formatear (solo disco nuevo)
sudo parted /dev/sda --script mklabel gpt mkpart primary ext4 0% 100%
sudo mkfs.ext4 -L DATASERV-DATA /dev/sda1

# 3. Montar
sudo mkdir -p /data
sudo mount /dev/sda1 /data

# 4. fstab (reemplazar UUID)
UUID=$(sudo blkid -s UUID -o value /dev/sda1)
echo "UUID=$UUID  /data  ext4  defaults,noatime  0  2" | sudo tee -a /etc/fstab

# 5. Migrar InfluxDB
sudo systemctl stop influxdb
sudo mkdir -p /data/influxdb
sudo cp -a /var/lib/influxdb/. /data/influxdb/
sudo chown -R influxdb:influxdb /data/influxdb

# 6. Migrar Grafana
sudo systemctl stop grafana-server
sudo mkdir -p /data/grafana
sudo cp -a /var/lib/grafana/. /data/grafana/
sudo chown -R grafana:grafana /data/grafana

# 7. Reiniciar todo
sudo systemctl start influxdb grafana-server
sudo systemctl status influxdb grafana-server mosquitto
```

---

## Notas importantes

- Siempre usar el **puerto USB 3.0 (azul)** del Jetson para mejor velocidad
- El SSD debe estar formateado como **ext4** — NTFS/exFAT no son recomendados en Linux
- Si el disco ya tiene datos de Windows (NTFS), usar `sudo wipefs -a /dev/sda` antes de formatear
- El parámetro `noatime` en fstab reduce escrituras innecesarias y prolonga vida del SSD
- Hacer respaldo de `/etc/influxdb/influxdb.conf` y `/etc/grafana/grafana.ini` antes de modificar
