# Sesión 001 — 2026-05-13

**Responsable:** GSALINAS  
**Duración:** Sesión completa  
**Temas:** Migración SSD, acceso remoto Tailscale, inicio proyecto SaaS Laravel

---

## 1. Migración SSD USB 240GB al Jetson Nano

### Estado inicial
- SSD ADATA SD600Q 240GB conectado al puerto USB 3.0 (azul) del Jetson
- Formato: NTFS (usado previamente en Windows)
- Contenido: ~81 GB de datos personales/respaldos

### Contenido encontrado en el SSD
| Carpeta | Tamaño |
|---|---|
| GoPro | 27 GB |
| Respaldo oficina | 20 GB |
| JETSON | 19 GB |
| Laptop | 15 GB |
| ADATA_SSDToolBoxSetup | 3 MB |
| SAT2022 | 500 KB |

### Opciones evaluadas para respaldar el contenido
| Opción | Evaluación | Decisión |
|---|---|---|
| Google Drive | ~81 GB no caben en plan gratis (15 GB). Plan pagado requerido | Descartado |
| Copiar al PC de desarrollo (192.168.1.69) | PC tenía ~214 GB libres. Viable sin costo | **Elegido** |
| Dejar SSD en NTFS y usar como está | Menos óptimo para Linux | Descartado |

### Respaldo ejecutado
Copia vía `scp` desde Jetson → PC Windows.  
Destino: `C:\Users\gsali\Desktop\respaldo_ssd\`

| Carpeta | Estado |
|---|---|
| GoPro | ✅ copiado |
| JETSON | ✅ copiado |
| Laptop | ✅ copiado |
| Respaldo oficina | ✅ copiado |
| SAT2022 | ✅ copiado |
| ADATA_SSDToolBoxSetup | ✅ copiado |

### Formateo y montaje del SSD
```
wipefs -a /dev/sda              # limpia particiones NTFS
parted GPT + partición única    # nueva tabla de particiones
mkfs.ext4 -L DATASERV-DATA     # formato Linux nativo
mount /dev/sda1 /data           # montado en /data
fstab con noatime               # montaje automático al arrancar
```

**Resultado:** 220 GB ext4 montados en `/data` en el Jetson ✅  
**UUID:** `f3cbad65-833e-455a-936f-247d308fde7d`

### Paso 5 — Migración InfluxDB al SSD ✅
```bash
sudo systemctl stop influxdb
sudo cp -a /var/lib/influxdb/. /data/influxdb/
sudo chown -R influxdb:influxdb /data/influxdb
# Rutas actualizadas en /etc/influxdb/influxdb.conf:
#   dir = "/data/influxdb/meta"
#   dir = "/data/influxdb/data"
#   wal-dir = "/data/influxdb/wal"
sudo systemctl start influxdb
```
**Verificado:** DB `dataserv` presente, último dato temperatura 27.2°C ✅

### Paso 6 — Migración Grafana al SSD ✅
```bash
sudo systemctl stop grafana-server
sudo cp -a /var/lib/grafana/. /data/grafana/
sudo chown -R grafana:grafana /data/grafana
# Rutas en /etc/default/grafana-server (NO en grafana.ini — el servicio las sobreescribe):
#   DATA_DIR=/data/grafana
#   LOG_DIR=/data/grafana/log
#   PLUGINS_DIR=/data/grafana/plugins
sudo systemctl restart grafana-server
```
> **Fix crítico:** Las rutas de Grafana 7.5.17 se configuran en `/etc/default/grafana-server`, no en `/etc/grafana/grafana.ini`. El servicio systemd usa variables de entorno que sobreescriben el .ini.

**Verificado:** HTTP 200, dashboard accesible ✅

### Paso 7 — Directorio logs del proyecto ✅
```bash
sudo mkdir -p /data/dataserv/logs
sudo chown -R dataserv:dataserv /data/dataserv
```

### Paso 8 — Verificación final ✅
| Componente | Estado | Ubicación |
|---|---|---|
| SSD `/data` | ✅ 208 GB libres | ext4, noatime, UUID: f3cbad65 |
| InfluxDB | ✅ activo | `/data/influxdb` |
| Último dato | ✅ 27.2°C | measurement `sensor` (no `sensor_data`) |
| Grafana | ✅ HTTP 200 | `/data/grafana` |
| Mosquitto | ✅ activo | sin cambios |

**Migración SSD completada al 100%** — microSD queda solo para OS.

---

## 2. Acceso Remoto — Tailscale

### Opciones evaluadas
| Opción | Pros | Contras | Decisión |
|---|---|---|---|
| Tailscale | Gratis, funciona con CGNAT, fácil | Requiere cuenta | **Elegido** |
| Port Forwarding | Sin software extra | Telmex/Izzi usan CGNAT, no funciona | Descartado |
| ngrok | Fácil | URL cambia en plan gratis | Descartado |

### Instalación realizada
- Tailscale 1.96.4 instalado en Jetson Nano (Ubuntu 18.04 ARM64)
- Habilitado en arranque: `systemctl enable tailscaled`
- Autenticado con cuenta: `gsalinasrdz@gmail.com`

### Red Tailscale activa
| Dispositivo | IP Tailscale | Estado |
|---|---|---|
| jetson-dataserv | `100.72.236.6` | 🟢 online |
| lap-gsalinasrdz | `100.111.80.95` | 🟢 online |
| cel-gsalinasrdz | `100.95.143.58` | 🔴 offline (instalar app) |

### Acceso desde cualquier red
```bash
ssh dataserv@100.72.236.6        # SSH
http://100.72.236.6:3000         # Grafana
http://100.72.236.6:8086         # InfluxDB
mqtt://100.72.236.6:1883         # MQTT
```

---

## 3. Proyecto SaaS — DATASERV IoT HVAC

### Concepto
Plataforma multi-tenant para vender el sistema de monitoreo HVAC como servicio a otras empresas industriales en México.

### Stack decidido
| Componente | Tecnología | Razón |
|---|---|---|
| Backend | Laravel (PHP) | HostGator cPanel solo soporta PHP |
| Base de datos | MySQL | Disponible en HostGator, no InfluxDB |
| Multi-tenancy | stancl/tenancy 3.10.0 | Subdominio por cliente automático |
| Autenticación | Laravel Sanctum 3.3.3 + JWT | Control total, sin costo, B2B industrial |
| Frontend | PHP + Chart.js | Compatible con hosting compartido |
| Alertas | PHPMailer | Email cuando temperatura fuera de rango |
| Infraestructura | HostGator Reseller cPanel | Ya contratado |

### Opciones de autenticación evaluadas
| Opción | Pros | Contras | Decisión |
|---|---|---|---|
| JWT propio (Sanctum) | Control total, sin costo | Implementación manual | **Elegido** |
| Auth0 | Listo en horas, MFA incluido | $23 USD/mes a escala | Descartado |
| Clerk | UI lista para Next.js | Costo similar a Auth0 | Descartado |

### Dominio
`dataserv.com.mx` (ya contratado en HostGator)

### Arquitectura de subdominios
```
dataserv.com.mx              ← Landing page + registro
app.dataserv.com.mx          ← Panel admin DATASERV
api.dataserv.com.mx          ← API REST (recibe datos Jetson)
empresa1.dataserv.com.mx     ← Dashboard cliente 1
empresa2.dataserv.com.mx     ← Dashboard cliente 2
```

### Módulos planificados
| Módulo | Descripción | Fase |
|---|---|---|
| 1. Landing + Registro | Página pública, alta de empresas | 2 |
| 2. Autenticación | Login por subdominio, roles, JWT | 1 |
| 3. API Ingesta | POST desde Jetson → MySQL | 1 |
| 4. Dashboard Monitoreo | Gráficas Chart.js, polling 30s | 1 |
| 5. Gestión de Nodos | Alta/baja, umbrales, CSV export | 2 |
| 6. Alertas | Email por temperatura/desconexión | 2 |
| 7. Panel Admin DATASERV | Gestión clientes, planes, stats | 3 |
| 8. Billing | Planes MXN, Stripe/Conekta fase 2 | 3 |

### Planes propuestos
| Plan | Nodos | Retención | Precio |
|---|---|---|---|
| Básico | 3 | 30 días | $299 MXN/mes |
| Profesional | 10 | 90 días | $799 MXN/mes |
| Enterprise | ilimitado | 1 año | $1,999 MXN/mes |

### Estado del proyecto Laravel
- Ubicación: `C:\Users\gsali\Desktop\dataserv-saas\`
- Laravel instalado ✅
- `stancl/tenancy` 3.10.0 instalado ✅
- `laravel/sanctum` 3.3.3 instalado ✅
- Configuración `.env` y módulos: **pendiente**

---

## Pendientes próxima sesión

### Migración SSD (prioridad)
- [ ] Migrar InfluxDB a `/data/influxdb`
- [ ] Migrar Grafana a `/data/grafana`
- [ ] Verificación final sistema HVAC

### SaaS Laravel
- [ ] Configurar `.env` con MySQL HostGator
- [ ] Publicar providers de Tenancy y Sanctum
- [ ] Crear migraciones: tenants, users, nodos, sensor_readings, alertas
- [ ] Módulo 3: API endpoint POST `/v1/datos`
- [ ] Módulo 2: Autenticación JWT
- [ ] Módulo 4: Dashboard con Chart.js

### Firmware
- [ ] SLORA002: ACS712 corriente + DS18B20
- [ ] SLORA003: sensor presión + DS18B20
