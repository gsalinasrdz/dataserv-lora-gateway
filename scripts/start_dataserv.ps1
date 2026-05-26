#Requires -RunAsAdministrator
# DATASERV LoRa Gateway — Arranque completo Windows + WSL2
# Ejecutar como Administrador: clic derecho -> "Ejecutar con PowerShell"

Write-Host ""
Write-Host "=================================================" -ForegroundColor Cyan
Write-Host "  DATASERV LoRa HVAC Gateway — Iniciando..." -ForegroundColor Cyan
Write-Host "=================================================" -ForegroundColor Cyan
Write-Host ""

# ── 1. Iniciar servicios WSL2 ─────────────────────────────────────────────────
Write-Host "[1/3] Iniciando servicios en WSL2..." -ForegroundColor Yellow
wsl -d Ubuntu-22.04 -u memowinlinux -- bash -c "cd ~/dataserv-lora-gateway && . ~/.nvm/nvm.sh && bash scripts/start_services.sh"
Write-Host ""

# ── 2. Obtener IP de WSL2 (cambia en cada reinicio) ──────────────────────────
Write-Host "[2/3] Configurando reenvio de puertos WSL2..." -ForegroundColor Yellow
$wslIp = (wsl -d Ubuntu-22.04 hostname -I).Trim().Split()[0]
Write-Host "      WSL2 IP: $wslIp" -ForegroundColor Gray

# Limpiar reglas anteriores (IP vieja)
netsh interface portproxy reset | Out-Null

# Puertos a redirigir: Windows 0.0.0.0:PUERTO -> WSL2:PUERTO
$ports = @(
    @{ port = 1883; name = "MQTT Mosquitto" },
    @{ port = 8086; name = "InfluxDB" },
    @{ port = 3000; name = "Node.js Gateway" },
    @{ port = 3001; name = "Grafana" }
)

foreach ($svc in $ports) {
    netsh interface portproxy add v4tov4 `
        listenport=$($svc.port) listenaddress=0.0.0.0 `
        connectport=$($svc.port) connectaddress=$wslIp | Out-Null
    Write-Host "      :$($svc.port) -> WSL2 ($($svc.name))" -ForegroundColor Gray
}

# ── 3. Reglas de firewall (solo crea si no existen) ──────────────────────────
Write-Host ""
Write-Host "[3/3] Verificando reglas de firewall..." -ForegroundColor Yellow

$fwPorts = @(1883, 8086, 3000, 3001)
foreach ($p in $fwPorts) {
    $rule = Get-NetFirewallRule -DisplayName "DATASERV Port $p" -ErrorAction SilentlyContinue
    if (-not $rule) {
        New-NetFirewallRule -DisplayName "DATASERV Port $p" `
            -Direction Inbound -Protocol TCP -LocalPort $p `
            -Action Allow -Profile Any | Out-Null
        Write-Host "      Firewall: puerto $p habilitado" -ForegroundColor Gray
    } else {
        Write-Host "      Firewall: puerto $p ya OK" -ForegroundColor Gray
    }
}

# ── Resumen ───────────────────────────────────────────────────────────────────
Write-Host ""
Write-Host "=================================================" -ForegroundColor Green
Write-Host "  DATASERV — Todos los servicios activos" -ForegroundColor Green
Write-Host "=================================================" -ForegroundColor Green
Write-Host ""
Write-Host "  MQTT       192.168.1.69:1883" -ForegroundColor White
Write-Host "  InfluxDB   http://192.168.1.69:8086" -ForegroundColor White
Write-Host "  Gateway    http://192.168.1.69:3000" -ForegroundColor White
Write-Host "  Grafana    http://192.168.1.69:3001  (admin/admin)" -ForegroundColor White
Write-Host "  Dashboard  http://192.168.1.69:3001/d/dataserv-hvac" -ForegroundColor White
Write-Host ""
Write-Host "  Portal GW  http://192.168.1.90:80" -ForegroundColor Cyan
Write-Host ""

# Mantener ventana abierta
Write-Host "Presiona cualquier tecla para cerrar..." -ForegroundColor Gray
$null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
