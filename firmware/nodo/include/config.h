#pragma once

// ── Identificacion del nodo ─────────────────────────────────────────────────
// CAMBIAR por cada unidad antes de flashear
#define NODO_ID         "SLORA001"
#define EQUIPO_TIPO     "SLORA-TEMP"

// ── Intervalo de transmision ────────────────────────────────────────────────
#define TX_INTERVAL_MS  30000         // 30 segundos entre transmisiones

// ── LoRa P2P ────────────────────────────────────────────────────────────────
// Debe coincidir exactamente con el gateway
#define LORA_FREQ       915.0f        // MHz — Banda ISM Mexico (ITU Region 2)
#define LORA_BW         125.0f        // kHz — ancho de banda
#define LORA_SF         9             // Spreading Factor (7=rapido/corto, 12=lento/largo alcance)
#define LORA_CR         7             // Coding Rate denominator (5-8)
#define LORA_POWER      14            // dBm potencia TX (max 22 dBm)
#define LORA_PREAMBLE   8             // simbolos de preambulo
#define LORA_SYNC_WORD  0x34          // sync word privado (0x12=LoRaWAN, 0x34=privado)

// ── Pines sensores ──────────────────────────────────────────────────────────
#define PIN_DS18B20     26            // OneWire — DS18B20 temperatura
#define PIN_ACS712      2             // ADC1 CH1 — ACS712 corriente
#define PIN_PRESION     3             // ADC1 CH2 — sensor presion 0-3.3V (opcional)
#define PIN_VBAT        1             // ADC1 CH0 — voltaje bateria (divisor interno)

// ── Calibracion ACS712-30A ──────────────────────────────────────────────────
// Con alimentacion 3.3V: Vref = 1.65V, sensibilidad = 66mV/A
#define ACS712_VREF         1.65f     // V en 0 amperios (Vcc/2 = 3.3/2)
#define ACS712_SENSITIVITY  0.066f    // V/A — modelo 30A
#define ACS712_SAMPLES      200       // muestras para calculo RMS
#define ACS712_SAMPLE_MS    100       // ventana de muestreo (ms)

// ── Calibracion bateria ─────────────────────────────────────────────────────
// HELTEC v3: divisor resistivo interno ~1:2 en pin VBAT
#define VBAT_DIVIDER        2.0f      // factor divisor
#define VBAT_ADC_REF        3.3f      // voltaje referencia ADC
#define VBAT_ADC_MAX        4095.0f   // resolucion 12-bit

// ── Pines OLED SSD1306 (128x64) ─────────────────────────────────────────────
#define OLED_SDA        17
#define OLED_SCL        18
#define OLED_RST        21
#define OLED_ADDR       0x3C
#define OLED_WIDTH      128
#define OLED_HEIGHT     64

// ── Pines especiales HELTEC v3 ───────────────────────────────────────────────
#define VEXT_CTRL       36            // Alimentacion externa radio+OLED (LOW=ON)

// ── Pines LoRa SX1262 ───────────────────────────────────────────────────────
#define LORA_NSS        8
#define LORA_SCK        9
#define LORA_MOSI       10
#define LORA_MISO       11
#define LORA_RST        12
#define LORA_DIO1       14
#define LORA_BUSY       13
