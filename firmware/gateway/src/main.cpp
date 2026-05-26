#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <RadioLib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "config.h"

// FreeRTOS (incluido con ESP32 Arduino core)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

// ── Hardware ──────────────────────────────────────────────────────────────────
SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);
TwoWire oledWire = TwoWire(0);
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &oledWire, OLED_RST);
WiFiClientSecure wifiClient;   // TLS para HiveMQ Cloud puerto 8883
PubSubClient     mqtt(wifiClient);
WebServer    configServer(80);
DNSServer    dnsServer;
Preferences  prefs;

// ── Config en tiempo de ejecucion (NVS, fallback a config.h) ─────────────────
static char rtMqttHost[64];
static int  rtMqttPort;
static char rtMqttUser[32];
static char rtMqttPass[64];
static char rtGwName[32];
static char rtGwClientId[32];

// ── FreeRTOS primitivas ───────────────────────────────────────────────────────
static SemaphoreHandle_t stateMux = nullptr;
static SemaphoreHandle_t logMux   = nullptr;
static QueueHandle_t     loraQ    = nullptr;

struct LoRaPacket {
    char  nodoId[32];
    char  payload[300];
    float temp;
    int   rssi;
    float snr;
};

// ── Estado compartido (protegido por stateMux) ────────────────────────────────
static uint32_t rxCount      = 0;
static uint32_t mqttFails    = 0;
static char     lastNodo[32] = "--";
static float    lastTemp     = 0.0f;
static int      lastRssi     = 0;
static bool     loraReady    = false;
static bool     apMode       = false;
static volatile bool mqttConnected = false;  // escrito solo desde taskMqtt
static volatile bool loraRxFlag   = false;   // seteado por ISR DIO1

void IRAM_ATTR onLoRaRx() {
    loraRxFlag = true;
}

// ── Log circular (protegido por logMux) ───────────────────────────────────────
#define LOG_LINES 24
#define LOG_WIDTH 80
static char    logBuf[LOG_LINES][LOG_WIDTH];
static uint8_t logHead  = 0;
static uint8_t logTotal = 0;

void logAppend(const char* msg) {
    if (!logMux) return;
    if (xSemaphoreTake(logMux, pdMS_TO_TICKS(20)) == pdTRUE) {
        strncpy(logBuf[logHead], msg, LOG_WIDTH - 1);
        logBuf[logHead][LOG_WIDTH - 1] = '\0';
        logHead = (logHead + 1) % LOG_LINES;
        if (logTotal < LOG_LINES) logTotal++;
        xSemaphoreGive(logMux);
    }
    Serial.println(msg);
}

// ── Carga config desde NVS ────────────────────────────────────────────────────
void loadConfig() {
    prefs.begin("mqtt_cfg", true);
    String h = prefs.getString("host", MQTT_HOST);
    rtMqttPort = prefs.getInt("port", MQTT_PORT);
    String u = prefs.getString("user", MQTT_USER);
    String p = prefs.getString("pass", MQTT_PASS);
    prefs.end();
    strncpy(rtMqttHost,   h.c_str(), sizeof(rtMqttHost)   - 1);
    strncpy(rtMqttUser,   u.c_str(), sizeof(rtMqttUser)   - 1);
    strncpy(rtMqttPass,   p.c_str(), sizeof(rtMqttPass)   - 1);

    prefs.begin("gw_cfg", true);
    String n = prefs.getString("name", "DATASERV-GW-01");
    String c = prefs.getString("cid",  MQTT_CLIENT_ID);
    prefs.end();
    strncpy(rtGwName,     n.c_str(), sizeof(rtGwName)     - 1);
    strncpy(rtGwClientId, c.c_str(), sizeof(rtGwClientId) - 1);
}

// ── OLED ──────────────────────────────────────────────────────────────────────
void oledInit() {
    oledWire.begin(OLED_SDA, OLED_SCL);
    if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        Serial.println("[OLED] Error init");
        return;
    }
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("DATASERV GATEWAY");
    display.println("Iniciando...");
    display.display();
}

void oledUpdate() {
    uint32_t rx = 0, fails = 0;
    char     nodo[32] = "--";
    float    temp = 0.0f;
    int      rssi = 0;

    if (stateMux && xSemaphoreTake(stateMux, pdMS_TO_TICKS(30)) == pdTRUE) {
        rx    = rxCount;
        fails = mqttFails;
        strncpy(nodo, lastNodo, sizeof(nodo) - 1);
        temp  = lastTemp;
        rssi  = lastRssi;
        xSemaphoreGive(stateMux);
    }

    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("DATASERV GATEWAY");
    if (apMode) {
        display.println("-- Config WiFi --");
        display.printf("AP:%s\n", WIFI_AP_SSID);
        display.printf("PW:%s\n", WIFI_AP_PASS);
        display.printf("IP:%s\n", WiFi.softAPIP().toString().c_str());
        display.println("Abrir navegador");
    } else {
        display.printf("WiFi:%s\n", WiFi.isConnected() ?
            WiFi.localIP().toString().c_str() : "OFF");
        display.printf("MQTT:%s\n", mqttConnected ? "OK" : "OFF");
        display.printf("LoRa:%s\n", loraReady ? "OK" : "ERR");
        display.printf("Nodo:%s\n", nodo);
        display.printf("RX:%lu E:%lu\n", rx, fails);
    }
    display.display();
}

void oledMsg(const char* line1, const char* line2 = "") {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("DATASERV GATEWAY");
    display.println(line1);
    display.println(line2);
    display.display();
}

// ── WiFi ──────────────────────────────────────────────────────────────────────
static bool tryConnect(const char* ssid, const char* pass) {
    if (!ssid || strlen(ssid) == 0) return false;
    Serial.printf("[WiFi] Intentando %s...\n", ssid);
    oledMsg("WiFi...", ssid);
    WiFi.disconnect(true);
    delay(200);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, pass);
    uint32_t t = millis();
    while (!WiFi.isConnected() && (millis() - t) < WIFI_TIMEOUT_MS) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();
    if (WiFi.isConnected()) {
        Serial.printf("[WiFi] Conectado %s — %s\n", ssid,
                      WiFi.localIP().toString().c_str());
        return true;
    }
    Serial.printf("[WiFi] Timeout: %s\n", ssid);
    WiFi.disconnect();
    delay(300);
    return false;
}

bool wifiConnect() {
    if (tryConnect(WIFI_SSID,  WIFI_PASS))  return true;
    if (tryConnect(WIFI_SSID2, WIFI_PASS2)) return true;

    prefs.begin("wifi_cfg", true);
    String ss = prefs.getString("ssid", "");
    String pp = prefs.getString("pass", "");
    prefs.end();
    if (ss.length() > 0 && tryConnect(ss.c_str(), pp.c_str())) return true;

    Serial.printf("[WiFi] Todas fallaron — AP: %s\n", WIFI_AP_SSID);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    delay(500);
    dnsServer.start(53, "*", WiFi.softAPIP());
    apMode = true;
    return false;
}

// ── HTML helpers ──────────────────────────────────────────────────────────────
static const char PAGE_CSS[] PROGMEM =
    "*{box-sizing:border-box;margin:0;padding:0}"
    "body{font-family:Arial,sans-serif;background:#0d1117;color:#e6edf3}"
    ".hdr{background:#161b22;border-bottom:1px solid #30363d;padding:14px 20px}"
    ".brand{color:#58a6ff;font-weight:bold;font-size:1.25em}"
    ".sub{color:#8b949e;font-size:.8em}"
    "nav{background:#0d1117;border-bottom:1px solid #21262d;display:flex;"
        "padding:0 16px;overflow-x:auto}"
    "nav a{color:#8b949e;text-decoration:none;padding:10px 14px;font-size:.9em;"
           "border-bottom:2px solid transparent;white-space:nowrap}"
    "nav a:hover,nav a.on{color:#58a6ff;border-bottom-color:#58a6ff}"
    ".wrap{max-width:1100px;margin:0 auto;padding:20px 24px}"
    ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:14px}"
    ".card{background:#161b22;border:1px solid #30363d;border-radius:8px;"
          "padding:18px;margin-bottom:14px}"
    ".card h3{color:#e6edf3;font-size:.95em;margin-bottom:14px;"
              "border-bottom:1px solid #21262d;padding-bottom:8px}"
    ".row{display:flex;justify-content:space-between;align-items:center;"
          "padding:7px 0;border-bottom:1px solid #0d1117}"
    ".row:last-child{border-bottom:none}"
    ".lbl{color:#8b949e;font-size:.88em}"
    ".val{color:#e6edf3;font-size:.88em;font-weight:500;text-align:right;"
          "max-width:65%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
    ".ok{color:#3fb950}.warn{color:#f0883e}.err{color:#f85149}"
    "label{display:block;color:#8b949e;font-size:.83em;margin:14px 0 4px}"
    "input,select{width:100%;padding:9px 11px;background:#010409;"
                  "border:1px solid #30363d;border-radius:6px;"
                  "color:#e6edf3;font-size:.93em}"
    "input:focus,select:focus{outline:none;border-color:#58a6ff}"
    ".btn{display:block;width:100%;margin-top:18px;padding:11px;"
          "border:none;border-radius:6px;font-size:.95em;font-weight:bold;cursor:pointer}"
    ".btn-g{background:#238636;color:#fff}.btn-g:hover{background:#2ea043}"
    ".btn-b{background:#1f6feb;color:#fff}.btn-b:hover{background:#388bfd}"
    ".btn-r{background:#da3633;color:#fff}.btn-r:hover{background:#f85149}"
    ".note{color:#8b949e;font-size:.78em;margin-top:10px;text-align:center}";

String pageHead(const char* title, const char* active) {
    String h;
    h.reserve(1400);
    h  = F("<!DOCTYPE html><html lang='es'><head>"
           "<meta charset='UTF-8'>"
           "<meta name='viewport' content='width=device-width,initial-scale=1'>"
           "<title>DATASERV - ");
    h += title;
    h += F("</title><style>");
    h += FPSTR(PAGE_CSS);
    h += F("</style></head><body>"
           "<div class='hdr'><div class='brand'>DATASERV</div>"
           "<div class='sub'>Gateway LoRa HVAC</div></div><nav>");
    const char* tabs[]   = {"status","wifi","mqtt","gateway","log","update"};
    const char* labels[] = {"Estado","WiFi","MQTT","Gateway","Log","OTA"};
    for (int i = 0; i < 6; i++) {
        h += "<a href='/"; h += tabs[i]; h += "'";
        if (strcmp(active, tabs[i]) == 0) h += " class='on'";
        h += ">"; h += labels[i]; h += "</a>";
    }
    h += F("</nav><div class='wrap'>");
    return h;
}

String pageFoot() { return F("</div></body></html>"); }

String row(const char* lbl, const String& val, const char* cls = "") {
    String r = "<div class='row'><span class='lbl'>"; r += lbl;
    r += "</span><span class='val "; r += cls; r += "'>"; r += val;
    r += "</span></div>";
    return r;
}

// ── Handlers web ──────────────────────────────────────────────────────────────
void handleRoot() {
    configServer.sendHeader("Location", "/status");
    configServer.send(302, "text/plain", "");
}

void handleStatus() {
    String pg = pageHead("Estado", "status");
    pg += F("<div class='grid'>"
            "<div class='card'><h3>Conexion</h3>"
            "<div class='row'><span class='lbl'>Modo</span>"
            "<span class='val' id='mode'>-</span></div>"
            "<div class='row'><span class='lbl'>Red WiFi</span>"
            "<span class='val' id='ssid'>-</span></div>"
            "<div class='row'><span class='lbl'>IP</span>"
            "<span class='val' id='ip'>-</span></div>"
            "<div class='row'><span class='lbl'>Senal WiFi</span>"
            "<span class='val' id='rssiw'>-</span></div>"
            "<div class='row'><span class='lbl'>MQTT Broker</span>"
            "<span class='val' id='broker'>-</span></div>"
            "<div class='row'><span class='lbl'>MQTT Estado</span>"
            "<span class='val' id='mqtts'>-</span></div>"
            "</div>"
            "<div class='card'><h3>LoRa / Nodos</h3>"
            "<div class='row'><span class='lbl'>Paquetes RX</span>"
            "<span class='val' id='rxc'>-</span></div>"
            "<div class='row'><span class='lbl'>Ultimo nodo</span>"
            "<span class='val' id='nodo'>-</span></div>"
            "<div class='row'><span class='lbl'>Temperatura</span>"
            "<span class='val' id='temp'>-</span></div>"
            "<div class='row'><span class='lbl'>RSSI nodo</span>"
            "<span class='val' id='nrssi'>-</span></div>"
            "</div>"
            "<div class='card'><h3>Sistema</h3>"
            "<div class='row'><span class='lbl'>Gateway</span>"
            "<span class='val' id='gwn'>-</span></div>"
            "<div class='row'><span class='lbl'>Client ID</span>"
            "<span class='val' id='cid'>-</span></div>"
            "<div class='row'><span class='lbl'>Uptime</span>"
            "<span class='val' id='upt'>-</span></div>"
            "<div class='row'><span class='lbl'>Errores MQTT</span>"
            "<span class='val' id='errs'>-</span></div>"
            "<div class='row'><span class='lbl'>mDNS</span>"
            "<span class='val ok'>dataserv-gateway.local</span></div>"
            "</div>"
            "</div>"
            "<script>"
            "function upd(){"
              "fetch('/api/status').then(r=>r.json()).then(d=>{"
                "document.getElementById('mode').textContent=d.ap_mode?'AP Config':'STA';"
                "document.getElementById('ssid').textContent=d.ssid;"
                "document.getElementById('ip').textContent=d.ip;"
                "document.getElementById('rssiw').textContent=d.rssi_wifi+'dBm';"
                "document.getElementById('broker').textContent=d.mqtt_host+':'+d.mqtt_port;"
                "var ms=document.getElementById('mqtts');"
                "ms.textContent=d.mqtt_ok?'Conectado':'Desconectado';"
                "ms.className='val '+(d.mqtt_ok?'ok':'err');"
                "document.getElementById('rxc').textContent=d.rx_count;"
                "document.getElementById('nodo').textContent=d.last_nodo;"
                "document.getElementById('temp').textContent=d.last_temp+'C';"
                "document.getElementById('nrssi').textContent=d.last_rssi+'dBm';"
                "document.getElementById('gwn').textContent=d.gw_name;"
                "document.getElementById('cid').textContent=d.client_id;"
                "var s=d.uptime,h=Math.floor(s/3600),"
                    "m=Math.floor((s%3600)/60),sc=s%60;"
                "document.getElementById('upt').textContent=h+'h '+m+'m '+sc+'s';"
                "document.getElementById('errs').textContent=d.mqtt_fails;"
              "}).catch(()=>{});"
            "}"
            "upd();setInterval(upd,3000);"
            "</script>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleApiStatus() {
    StaticJsonDocument<384> doc;

    if (stateMux && xSemaphoreTake(stateMux, pdMS_TO_TICKS(50)) == pdTRUE) {
        doc["rx_count"]   = rxCount;
        doc["mqtt_fails"] = mqttFails;
        doc["last_nodo"]  = lastNodo;
        doc["last_temp"]  = lastTemp;
        doc["last_rssi"]  = lastRssi;
        xSemaphoreGive(stateMux);
    }

    doc["ap_mode"]   = apMode;
    doc["ssid"]      = apMode ? WIFI_AP_SSID : WiFi.SSID().c_str();
    doc["ip"]        = apMode ? WiFi.softAPIP().toString().c_str()
                              : WiFi.localIP().toString().c_str();
    doc["rssi_wifi"] = apMode ? 0 : WiFi.RSSI();
    doc["mqtt_ok"]   = mqttConnected;
    doc["mqtt_host"] = rtMqttHost;
    doc["mqtt_port"] = rtMqttPort;
    doc["gw_name"]   = rtGwName;
    doc["client_id"] = rtGwClientId;
    doc["uptime"]    = millis() / 1000;

    String out;
    serializeJson(doc, out);
    configServer.send(200, "application/json", out);
}

void handleApiScan() {
    // Bloquea el portal task ~2-5s — aceptable, otras tasks siguen corriendo
    int n = WiFi.scanNetworks();
    String json = "[";
    for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        json += "{\"ssid\":\""; json += WiFi.SSID(i);
        json += "\",\"rssi\":"; json += WiFi.RSSI(i);
        json += ",\"secure\":";
        json += (WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false");
        json += "}";
    }
    json += "]";
    WiFi.scanDelete();
    configServer.send(200, "application/json", json);
}

void handleApiLog() {
    String json = "[";
    bool first = true;
    if (logMux && xSemaphoreTake(logMux, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (uint8_t i = 0; i < logTotal; i++) {
            int idx = (logHead - logTotal + i + LOG_LINES) % LOG_LINES;
            if (!first) json += ",";
            json += "\"";
            for (char* c = logBuf[idx]; *c; c++) {
                if      (*c == '"')  json += "\\\"";
                else if (*c == '\\') json += "\\\\";
                else                 json += *c;
            }
            json += "\"";
            first = false;
        }
        xSemaphoreGive(logMux);
    }
    json += "]";
    configServer.send(200, "application/json", json);
}

void handleWifi() {
    String pg = pageHead("WiFi", "wifi");
    pg += F("<div class='card'><h3>Configurar WiFi</h3>"
            "<form method='POST' action='/save-wifi'>"
            "<label>Nombre de la red (SSID)</label>"
            "<input type='text' name='ssid' id='ssid_in' "
                   "placeholder='Mi red WiFi' required maxlength='32'>"
            "<button type='button' class='btn btn-b' "
                    "onclick='scan()'>Escanear redes disponibles</button>"
            "<select id='nets' style='display:none;margin-top:8px' "
                    "onchange=\"document.getElementById('ssid_in').value=this.value\">"
            "</select>"
            "<label>Contrasena</label>"
            "<input type='password' name='pass' "
                   "placeholder='Contrasena WiFi' maxlength='64'>"
            "<button type='submit' class='btn btn-g'>Guardar y Conectar</button>"
            "</form>"
            "<div class='note'>El gateway se reiniciara automaticamente.</div></div>"
            "<script>"
            "function scan(){"
              "var btn=document.querySelector('.btn-b');"
              "btn.textContent='Escaneando...';btn.disabled=true;"
              "var sel=document.getElementById('nets');"
              "sel.style.display='none';"
              "fetch('/api/scan').then(r=>r.json()).then(d=>{"
                "sel.innerHTML='<option value=\"\">-- Seleccionar red --</option>';"
                "d.forEach(n=>{"
                  "var o=document.createElement('option');"
                  "o.value=n.ssid;"
                  "o.textContent=n.ssid+' ('+n.rssi+'dBm'+(n.secure?' [seg]':'')+\"'\";"
                  "sel.appendChild(o);"
                "});"
                "sel.style.display='block';"
                "btn.textContent='Escanear redes disponibles';"
                "btn.disabled=false;"
              "}).catch(()=>{"
                "btn.textContent='Escanear redes disponibles';"
                "btn.disabled=false;"
              "});"
            "}"
            "</script>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleMqtt() {
    String pg = pageHead("MQTT", "mqtt");
    pg += "<div class='card'><h3>Broker MQTT</h3>"
          "<form method='POST' action='/save-mqtt'>"
          "<label>Host / IP del broker</label>"
          "<input type='text' name='host' value='"; pg += rtMqttHost;
    pg += "' required maxlength='64'>"
          "<label>Puerto</label>"
          "<input type='number' name='port' value='"; pg += rtMqttPort;
    pg += "' min='1' max='65535' required>"
          "<label>Usuario</label>"
          "<input type='text' name='user' value='"; pg += rtMqttUser;
    pg += "' maxlength='32'>"
          "<label>Contrasena</label>"
          "<input type='password' name='pass' "
          "placeholder='Sin cambios si se deja vacio' maxlength='64'>"
          "<button type='submit' class='btn btn-g'>Guardar y Reconectar</button>"
          "</form>"
          "<div class='note'>El gateway se reiniciara para aplicar los cambios.</div></div>";
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleGateway() {
    String pg = pageHead("Gateway", "gateway");
    pg += "<div class='card'><h3>Identificacion del Gateway</h3>"
          "<form method='POST' action='/save-gateway'>"
          "<label>Nombre del Gateway</label>"
          "<input type='text' name='name' value='"; pg += rtGwName;
    pg += "' required maxlength='32' placeholder='DATASERV-GW-01'>"
          "<label>MQTT Client ID</label>"
          "<input type='text' name='cid' value='"; pg += rtGwClientId;
    pg += "' required maxlength='32' placeholder='heltec-gateway-01'>"
          "<button type='submit' class='btn btn-g'>Guardar y Reiniciar</button>"
          "</form>"
          "<div class='note'>El Client ID debe ser unico si hay multiples "
          "gateways.</div></div>";
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleLog() {
    String pg = pageHead("Log", "log");
    pg += F("<div class='card'>"
            "<h3>Log en vivo "
            "<span style='color:#3fb950;font-size:.8em' id='st'>&#9679;</span></h3>"
            "<div id='log' style='font-family:monospace;font-size:.8em;"
                 "color:#8b949e;background:#010409;padding:12px;"
                 "border-radius:4px;min-height:200px;max-height:400px;"
                 "overflow-y:auto'>"
            "<span style='color:#30363d'>Esperando mensajes...</span>"
            "</div></div>"
            "<script>"
            "var prev='';"
            "function upd(){"
              "fetch('/api/log').then(r=>r.json()).then(d=>{"
                "var s=JSON.stringify(d);"
                "if(s===prev)return;"
                "prev=s;"
                "var el=document.getElementById('log');"
                "el.innerHTML=d.length?"
                  "d.map(l=>'<div>'+l+'</div>').join(''):"
                  "'<span style=\"color:#30363d\">Sin mensajes</span>';"
                "el.scrollTop=el.scrollHeight;"
                "document.getElementById('st').style.color='#3fb950';"
              "}).catch(()=>{"
                "document.getElementById('st').style.color='#f85149';"
              "});"
            "}"
            "upd();setInterval(upd,1500);"
            "</script>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleOtaPage() {
    String pg = pageHead("OTA", "update");
    pg += F("<div class='card'>"
            "<h3>Actualizacion OTA</h3>"
            "<form id='frm' method='POST' action='/update' "
                  "enctype='multipart/form-data'>"
            "<label>Archivo firmware (.bin)</label>"
            "<input type='file' name='firmware' accept='.bin' required "
                   "style='padding:8px;cursor:pointer'>"
            "<button type='submit' class='btn btn-b' id='upbtn'>"
            "Subir Firmware</button>"
            "</form>"
            "<div id='prog' style='display:none;margin-top:16px'>"
            "<div style='background:#21262d;border-radius:4px;height:8px'>"
            "<div id='bar' style='background:#1f6feb;height:8px;"
                 "border-radius:4px;width:0%;transition:width .3s'></div>"
            "</div>"
            "<p class='note' id='msg' style='margin-top:8px'>Subiendo...</p>"
            "</div>"
            "<div class='note' style='margin-top:16px'>"
            "Genera el .bin en PlatformIO: Build → .pio/build/heltec_gateway/firmware.bin"
            "</div></div>"
            "<script>"
            "document.getElementById('frm').onsubmit=function(e){"
              "e.preventDefault();"
              "var f=document.querySelector('[name=firmware]').files[0];"
              "if(!f)return;"
              "var fd=new FormData();"
              "fd.append('firmware',f);"
              "document.getElementById('upbtn').disabled=true;"
              "document.getElementById('prog').style.display='block';"
              "var x=new XMLHttpRequest();"
              "x.upload.onprogress=function(ev){"
                "if(ev.lengthComputable){"
                  "var p=Math.round(ev.loaded/ev.total*100);"
                  "document.getElementById('bar').style.width=p+'%';"
                  "document.getElementById('msg').textContent='Subiendo '+p+'%...';"
                "}"
              "};"
              "x.onload=function(){"
                "if(x.status===200){"
                  "document.getElementById('bar').style.background='#3fb950';"
                  "document.getElementById('msg').textContent="
                    "'Completado! Reiniciando...';"
                "} else {"
                  "document.getElementById('bar').style.background='#f85149';"
                  "document.getElementById('msg').textContent='Error: '+x.responseText;"
                  "document.getElementById('upbtn').disabled=false;"
                "}"
              "};"
              "x.open('POST','/update');"
              "x.send(fd);"
            "};"
            "</script>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
}

void handleOtaUpload() {
    HTTPUpload& upload = configServer.upload();
    if (upload.status == UPLOAD_FILE_START) {
        Serial.printf("[OTA] Inicio: %s\n", upload.filename.c_str());
        logAppend("[OTA] Iniciando actualizacion...");
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(Serial);
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            Update.printError(Serial);
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (Update.end(true)) {
            Serial.printf("[OTA] OK: %u bytes\n", upload.totalSize);
            logAppend("[OTA] Completado — reiniciando");
        } else {
            Update.printError(Serial);
            logAppend("[OTA] Error al finalizar");
        }
    }
}

void handleOtaResult() {
    if (Update.hasError()) {
        String err = "[OTA] Fallo: ";
        err += Update.errorString();
        configServer.send(500, "text/plain", err);
    } else {
        configServer.send(200, "text/plain", "OK");
        delay(500);
        ESP.restart();
    }
}

void handleSaveWifi() {
    String ssid = configServer.arg("ssid");
    String pass = configServer.arg("pass");
    ssid.trim();
    if (ssid.length() == 0) {
        configServer.send(400, "text/plain", "SSID requerido");
        return;
    }
    prefs.begin("wifi_cfg", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();

    Serial.printf("[WiFi] Guardado: %s — reiniciando\n", ssid.c_str());
    String pg = pageHead("Guardado", "wifi");
    pg += F("<div class='card' style='text-align:center'>"
            "<h3 style='color:#3fb950;border:none'>Credenciales guardadas</h3>"
            "<p style='color:#8b949e;margin-top:12px'>"
            "Reiniciando y conectando a la nueva red...</p>"
            "<p class='note' style='margin-top:16px'>Puedes cerrar esta pagina.</p>"
            "</div>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
    delay(1500);
    ESP.restart();
}

void handleSaveMqtt() {
    String host = configServer.arg("host");
    String port = configServer.arg("port");
    String user = configServer.arg("user");
    String pass = configServer.arg("pass");
    host.trim(); user.trim();
    if (host.length() == 0) {
        configServer.send(400, "text/plain", "Host requerido");
        return;
    }
    prefs.begin("mqtt_cfg", false);
    prefs.putString("host", host);
    prefs.putInt("port", port.toInt() > 0 ? port.toInt() : MQTT_PORT);
    prefs.putString("user", user);
    if (pass.length() > 0) prefs.putString("pass", pass);
    prefs.end();

    Serial.printf("[MQTT] Config guardada: %s — reiniciando\n", host.c_str());
    String pg = pageHead("Guardado", "mqtt");
    pg += F("<div class='card' style='text-align:center'>"
            "<h3 style='color:#3fb950;border:none'>Configuracion MQTT guardada</h3>"
            "<p style='color:#8b949e;margin-top:12px'>"
            "Reiniciando para aplicar los cambios...</p>"
            "<p class='note' style='margin-top:16px'>Puedes cerrar esta pagina.</p>"
            "</div>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
    delay(1500);
    ESP.restart();
}

void handleSaveGateway() {
    String name = configServer.arg("name");
    String cid  = configServer.arg("cid");
    name.trim(); cid.trim();
    if (name.length() == 0 || cid.length() == 0) {
        configServer.send(400, "text/plain", "Nombre y Client ID requeridos");
        return;
    }
    prefs.begin("gw_cfg", false);
    prefs.putString("name", name);
    prefs.putString("cid",  cid);
    prefs.end();

    Serial.printf("[GW] Identidad: %s/%s — reiniciando\n",
                  name.c_str(), cid.c_str());
    String pg = pageHead("Guardado", "gateway");
    pg += F("<div class='card' style='text-align:center'>"
            "<h3 style='color:#3fb950;border:none'>Identidad del gateway guardada</h3>"
            "<p style='color:#8b949e;margin-top:12px'>"
            "Reiniciando para aplicar los cambios...</p>"
            "<p class='note' style='margin-top:16px'>Puedes cerrar esta pagina.</p>"
            "</div>");
    pg += pageFoot();
    configServer.send(200, "text/html", pg);
    delay(1500);
    ESP.restart();
}

void setupWebServer() {
    configServer.on("/",            HTTP_GET,  handleRoot);
    configServer.on("/status",      HTTP_GET,  handleStatus);
    configServer.on("/wifi",        HTTP_GET,  handleWifi);
    configServer.on("/mqtt",        HTTP_GET,  handleMqtt);
    configServer.on("/gateway",     HTTP_GET,  handleGateway);
    configServer.on("/log",         HTTP_GET,  handleLog);
    configServer.on("/update",      HTTP_GET,  handleOtaPage);
    configServer.on("/update",      HTTP_POST, handleOtaResult, handleOtaUpload);
    configServer.on("/api/status",  HTTP_GET,  handleApiStatus);
    configServer.on("/api/scan",    HTTP_GET,  handleApiScan);
    configServer.on("/api/log",     HTTP_GET,  handleApiLog);
    configServer.on("/save-wifi",   HTTP_POST, handleSaveWifi);
    configServer.on("/save-mqtt",   HTTP_POST, handleSaveMqtt);
    configServer.on("/save-gateway",HTTP_POST, handleSaveGateway);
    configServer.onNotFound([]() {
        configServer.sendHeader("Location", "/");
        configServer.send(302, "text/plain", "");
    });
    configServer.begin();
    IPAddress ip = apMode ? WiFi.softAPIP() : WiFi.localIP();
    Serial.printf("[Web] Portal: http://%s\n", ip.toString().c_str());
}

// ── MQTT ──────────────────────────────────────────────────────────────────────
void mqttConnect() {
    if (mqtt.connected()) return;
    if (!WiFi.isConnected()) return;

    // HiveMQ Cloud requiere TLS. setInsecure() acepta cualquier certificado
    // válido sin necesidad de cargar el CA root en flash.
    wifiClient.setInsecure();

    mqtt.setServer(rtMqttHost, rtMqttPort);
    mqtt.setBufferSize(512);
    mqtt.setKeepAlive(MQTT_KEEPALIVE);

    Serial.printf("[MQTT] Conectando %s:%d (TLS)...\n", rtMqttHost, rtMqttPort);
    if (mqtt.connect(rtGwClientId, rtMqttUser, rtMqttPass)) {
        mqttConnected = true;
        char pl[96];
        snprintf(pl, sizeof(pl), "{\"gw\":\"%s\",\"status\":\"online\"}", rtGwName);
        mqtt.publish("gateway/status", pl, true);
        Serial.printf("[MQTT] Conectado — %s\n", rtGwClientId);
        logAppend("[MQTT] Conectado");
    } else {
        mqttConnected = false;
        Serial.printf("[MQTT] Fallo rc=%d\n", mqtt.state());
        if (stateMux && xSemaphoreTake(stateMux, pdMS_TO_TICKS(20)) == pdTRUE) {
            mqttFails++;
            xSemaphoreGive(stateMux);
        }
    }
}

// ── InfluxDB escritura directa ─────────────────────────────────────────────────
void influxWrite(const char* nodoId, float temp, int rssi, float snr) {
#if INFLUX_ENABLED
    if (!WiFi.isConnected()) return;
    HTTPClient http;
    char url[128];
    snprintf(url, sizeof(url),
             "http://%s:%d/write?db=%s&precision=s",
             INFLUX_HOST, INFLUX_PORT, INFLUX_DB);
    http.begin(url);
    http.addHeader("Content-Type", "text/plain");
    char line[128];
    snprintf(line, sizeof(line),
             "sensor,nodo_id=%s temperatura=%.2f,rssi=%di,snr=%.1f",
             nodoId, temp, rssi, snr);
    int code = http.POST(line);
    http.end();
    char msg[64];
    snprintf(msg, sizeof(msg), "[Influx] %s HTTP:%d", nodoId, code);
    logAppend(msg);
#endif
}

// ── LoRa ──────────────────────────────────────────────────────────────────────
bool loraInit() {
    SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
    int state = radio.begin(LORA_FREQ, LORA_BW, LORA_SF, LORA_CR,
                            LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE, 1.8f);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] Init error: %d\n", state);
        return false;
    }
    radio.setCurrentLimit(140.0f);
    radio.setDio2AsRfSwitch(true);
    radio.setPacketReceivedAction(onLoRaRx);
    state = radio.startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] RX error: %d\n", state);
        return false;
    }
    Serial.printf("[LoRa] RX listo — %.1fMHz SF%d BW%.0fkHz\n",
                  LORA_FREQ, LORA_SF, LORA_BW);
    logAppend("[LoRa] RX listo");
    return true;
}

// Llamado exclusivamente desde taskLoRa (Core 1)
void processPacket() {
    uint8_t buf[257];
    size_t  len = 256;
    int state = radio.readData(buf, len);
    if (state != RADIOLIB_ERR_NONE) {
        radio.startReceive();
        return;
    }
    buf[len] = '\0';
    int   rssi = (int)radio.getRSSI();
    float snr  = radio.getSNR();

    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, (char*)buf)) {
        radio.startReceive();
        return;
    }
    doc["rssi"] = rssi;
    doc["snr"]  = round(snr * 10.0f) / 10.0f;

    const char* nodoId = doc["nodo_id"] | "unknown";
    float temp = doc["temperatura"] | 0.0f;

    // Actualizar estado compartido
    if (stateMux && xSemaphoreTake(stateMux, pdMS_TO_TICKS(50)) == pdTRUE) {
        rxCount++;
        strncpy(lastNodo, nodoId, sizeof(lastNodo) - 1);
        lastTemp = temp;
        lastRssi = rssi;
        xSemaphoreGive(stateMux);
    }

    // Encolar para taskMqtt (no llamar mqtt.publish desde Core 1)
    LoRaPacket pkt = {};
    strncpy(pkt.nodoId, nodoId, sizeof(pkt.nodoId) - 1);
    serializeJson(doc, pkt.payload, sizeof(pkt.payload));
    pkt.temp = temp;
    pkt.rssi = rssi;
    pkt.snr  = snr;
    if (loraQ) xQueueSend(loraQ, &pkt, pdMS_TO_TICKS(10));

    char logMsg[80];
    snprintf(logMsg, sizeof(logMsg),
             "[LoRa] RX %s %.1fC %ddBm SNR%.1f", nodoId, temp, rssi, snr);
    logAppend(logMsg);

    radio.startReceive();
}

// ── FreeRTOS Tasks ────────────────────────────────────────────────────────────

// Core 1 — prioridad 3 — maneja el radio SX1262 exclusivamente
void taskLoRa(void*) {
    for (;;) {
        if (loraReady && loraRxFlag) {
            loraRxFlag = false;
            processPacket();
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// Core 0 — prioridad 2 — MQTT loop, reconexion, drain de la cola LoRa
void taskMqtt(void*) {
    uint32_t lastRetry = 0;
    for (;;) {
        if (!apMode) {
            if (mqtt.connected()) {
                mqttConnected = true;
                mqtt.loop();
            } else {
                mqttConnected = false;
                uint32_t now = millis();
                if (now - lastRetry > 10000) {
                    lastRetry = now;
                    if (!WiFi.isConnected()) WiFi.reconnect();
                    mqttConnect();
                }
            }
        }

        // Drenar cola de paquetes LoRa
        LoRaPacket pkt;
        while (loraQ && xQueueReceive(loraQ, &pkt, 0) == pdTRUE) {
            // Publicar por MQTT
            if (mqtt.connected()) {
                char topic[80];
                snprintf(topic, sizeof(topic), "%s/%s/data",
                         MQTT_TOPIC_BASE, pkt.nodoId);
                if (mqtt.publish(topic, pkt.payload, false)) {
                    char msg[80];
                    snprintf(msg, sizeof(msg), "[MQTT] -> %s", topic);
                    logAppend(msg);
                } else {
                    logAppend("[MQTT] publish fail");
                    if (stateMux && xSemaphoreTake(stateMux,
                                                   pdMS_TO_TICKS(20)) == pdTRUE) {
                        mqttFails++;
                        xSemaphoreGive(stateMux);
                    }
                }
            }
            // Escritura directa a InfluxDB
            influxWrite(pkt.nodoId, pkt.temp, pkt.rssi, pkt.snr);
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Core 0 — prioridad 1 — portal web, DNS, OTA
void taskPortal(void*) {
    for (;;) {
        if (apMode) dnsServer.processNextRequest();
        configServer.handleClient();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

// Core 0 — prioridad 1 — OLED cada 5s
void taskOled(void*) {
    for (;;) {
        oledUpdate();
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

// ── Setup ─────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && (millis() - t0) < 4000);
    delay(200);
    Serial.println("\n[DATASERV] Gateway LoRa HVAC v3.0");

    pinMode(VEXT_CTRL, OUTPUT);
    digitalWrite(VEXT_CTRL, LOW);
    delay(100);
    pinMode(LORA_RST, OUTPUT);
    digitalWrite(LORA_RST, LOW);
    delay(20);
    digitalWrite(LORA_RST, HIGH);
    delay(100);

    // Crear primitivas FreeRTOS antes de cualquier logAppend
    stateMux = xSemaphoreCreateMutex();
    logMux   = xSemaphoreCreateMutex();
    loraQ    = xQueueCreate(8, sizeof(LoRaPacket));

    loadConfig();
    oledInit();
    delay(1000);

    bool wifiOk = wifiConnect();
    setupWebServer();

    if (wifiOk) {
        // mDNS: accesible como http://dataserv-gateway.local
        if (MDNS.begin("dataserv-gateway")) {
            MDNS.addService("http", "tcp", 80);
            Serial.println("[mDNS] dataserv-gateway.local activo");
            logAppend("[mDNS] dataserv-gateway.local");
        }
        mqttConnect();
    }

    loraReady = loraInit();
    if (!loraReady) {
        oledMsg("LoRa FAIL", "Revisar hardware");
        Serial.println("[ERROR] LoRa no iniciado");
    }

    // Crear tasks FreeRTOS
    // taskLoRa en Core 1 (APP_CPU), prioridad mas alta para no perder paquetes RF
    xTaskCreatePinnedToCore(taskLoRa,   "LoRa",   4096, NULL, 3, NULL, 1);
    // Las demas en Core 0 (PRO_CPU, comparte con WiFi stack)
    xTaskCreatePinnedToCore(taskMqtt,   "MQTT",   6144, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(taskPortal, "Portal", 8192, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(taskOled,   "OLED",   8192, NULL, 1, NULL, 0);

    Serial.println("[DATASERV] Tasks iniciados");
    oledUpdate();
}

// ── Loop — vacio, todo corre en tasks ────────────────────────────────────────
void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
