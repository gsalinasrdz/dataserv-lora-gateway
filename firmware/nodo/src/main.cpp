#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <RadioLib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ArduinoJson.h>
#include "config.h"

// ── Hardware ─────────────────────────────────────────────────────────────────
SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);

TwoWire oledWire = TwoWire(0);
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &oledWire, OLED_RST);

OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);

// ── Estado ───────────────────────────────────────────────────────────────────
static uint32_t txCount   = 0;
static bool     loraReady = false;
static uint32_t lastTxMs  = 0;

// ── OLED ─────────────────────────────────────────────────────────────────────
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
    display.println("DATASERV");
    display.println(NODO_ID);
    display.println(EQUIPO_TIPO);
    display.println("Iniciando...");
    display.display();
}

void oledShowTx(float temp, float corr, float pres, float vbat, int rssi, uint32_t count) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("DATASERV NODO");
    display.println(NODO_ID);
    display.println("--------------");
    display.printf("T:%.1fC  I:%.2fA\n", temp, corr);
    display.printf("P:%.3fV V:%.2fV\n", pres, vbat);
    display.printf("RSSI: %d dBm\n", rssi);
    display.printf("TX: #%lu", count);
    display.display();
}

void oledShowError(const char* msg) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("! ERROR !");
    display.println(msg);
    display.display();
}

// ── Sensores ─────────────────────────────────────────────────────────────────
float readCorriente() {
    long sumSq = 0;
    int n = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < ACS712_SAMPLE_MS) {
        int raw = analogRead(PIN_ACS712);
        float v = raw * VBAT_ADC_REF / VBAT_ADC_MAX;
        float i = (v - ACS712_VREF) / ACS712_SENSITIVITY;
        // Escalar a mA para acumular en long, evita drift float
        long iMA = (long)(i * 1000.0f);
        sumSq += iMA * iMA;
        n++;
    }
    if (n == 0) return 0.0f;
    return sqrtf((float)sumSq / (float)n) / 1000.0f;
}

float readPresion() {
    int raw = analogRead(PIN_PRESION);
    return raw * VBAT_ADC_REF / VBAT_ADC_MAX;
}

float readVbat() {
    int raw = analogRead(PIN_VBAT);
    float v = raw * VBAT_ADC_REF / VBAT_ADC_MAX;
    return roundf(v * VBAT_DIVIDER * 100.0f) / 100.0f;
}

// ── LoRa ─────────────────────────────────────────────────────────────────────
bool loraInit() {
    SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
    int state = radio.begin(
        LORA_FREQ, LORA_BW, LORA_SF, LORA_CR,
        LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE, 1.8f
    );
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] Init error: %d\n", state);
        return false;
    }
    radio.setCurrentLimit(140.0f);
    radio.setDio2AsRfSwitch(true);
    Serial.printf("[LoRa] OK — %.1fMHz SF%d BW%.0fkHz\n",
                  LORA_FREQ, LORA_SF, LORA_BW);
    return true;
}

bool loraTx(const char* json) {
    int state = radio.transmit((uint8_t*)json, strlen(json));
    return (state == RADIOLIB_ERR_NONE);
}

// ── Setup ────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.printf("\n[DATASERV] Nodo %s (%s)\n", NODO_ID, EQUIPO_TIPO);

    // HELTEC v3: activar alimentacion del radio SX1262
    pinMode(VEXT_CTRL, OUTPUT);
    digitalWrite(VEXT_CTRL, LOW);   // LOW = encendido en HELTEC v3
    delay(100);

    // Reset del radio por pin de control
    pinMode(LORA_RST, OUTPUT);
    digitalWrite(LORA_RST, LOW);
    delay(20);
    digitalWrite(LORA_RST, HIGH);
    delay(100);

    oledInit();
    delay(1500);

    ds18b20.begin();
    int sensorCount = ds18b20.getDeviceCount();
    Serial.printf("[DS18B20] Sensores detectados: %d\n", sensorCount);
    if (sensorCount == 0) {
        Serial.println("[DS18B20] ADVERTENCIA: ninguno detectado — verificar pin y resistencia pull-up 4.7k");
    }

// ── Discovery DS18B20 (solo con -DDISCOVERY_MODE) ──────────────────────────
#ifdef DISCOVERY_MODE
    {
        int found = ds18b20.getDeviceCount();
        Serial.printf("[Discovery] %d sensores encontrados en GPIO%d:\n", found, PIN_DS18B20);
        DeviceAddress da;
        for (int i = 0; i < found; i++) {
            if (ds18b20.getAddress(da, i)) {
                Serial.printf("  sensor[%d]: { ", i);
                for (int j = 0; j < 8; j++) {
                    Serial.printf("0x%02X%s", da[j], (j < 7) ? ", " : " ");
                }
                Serial.println("}");
                ds18b20.requestTemperaturesByAddress(da);
                delay(750);
                Serial.printf("             temp: %.2f C\n", ds18b20.getTempC(da));
            }
        }
        Serial.println("[Discovery] Pegar los valores en config.h -> DS18B20_ADDRS");
        Serial.println("[Discovery] Luego quitar -DDISCOVERY_MODE de platformio.ini y re-flashear");
        while (true) delay(1000);
    }
#endif

    // Configurar ADC para pines de sensores
    analogReadResolution(12);

    loraReady = loraInit();
    if (!loraReady) {
        oledShowError("LoRa FAIL");
        Serial.println("[ERROR] LoRa no iniciado");
    }
}

// ── Loop ─────────────────────────────────────────────────────────────────────
void loop() {
    uint32_t now = millis();
    if ((now - lastTxMs) < TX_INTERVAL_MS) return;
    lastTxMs = now;

    // Leer temperatura DS18B20
    ds18b20.requestTemperatures();
    delay(750);
    float temperatura = ds18b20.getTempCByIndex(0);

    if (temperatura == DEVICE_DISCONNECTED_C) {
        Serial.println("[DS18B20] Sensor desconectado");
        oledShowError("DS18B20 FAIL");
        return;
    }

    // Leer sensores adicionales
    float corriente = readCorriente();
    float presion   = readPresion();
    float vbat      = readVbat();

    txCount++;
    Serial.printf("[Sensor] T:%.2fC  I:%.3fA  P:%.3fV  Vbat:%.2fV\n",
                  temperatura, corriente, presion, vbat);

    // Construir JSON
    StaticJsonDocument<256> doc;
    doc["nodo_id"]     = NODO_ID;
    doc["equipo"]      = EQUIPO_TIPO;
    doc["temperatura"] = roundf(temperatura * 10.0f) / 10.0f;
    doc["corriente"]   = roundf(corriente * 100.0f) / 100.0f;
    doc["presion"]     = roundf(presion * 1000.0f) / 1000.0f;
    doc["vbat"]        = vbat;
    doc["tx"]          = txCount;

    char json[256];
    serializeJson(doc, json, sizeof(json));
    Serial.printf("[TX] %s\n", json);

    // Transmitir por LoRa
    if (loraReady) {
        bool ok = loraTx(json);
        int rssi = ok ? (int)radio.getRSSI() : 0;
        Serial.printf("[LoRa] TX %s\n", ok ? "OK" : "FAIL");
        oledShowTx(temperatura, corriente, presion, vbat, rssi, txCount);
    } else {
        oledShowError("LoRa no init");
    }
}
