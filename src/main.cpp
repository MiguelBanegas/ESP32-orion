#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <ModbusRTU.h>

#include "version.h"
#include "web.h"

AsyncWebServer server(8080);
WiFiManager wm;
ModbusRTU mb;

// Configuración API
const char* API_ENDPOINT = "https://api.orion.mabcontrol.ar/api/energy/1p2w";
const char* DEVICE_UID = "ESP32_ORION_001"; 
const int DEVICE_ID = 1;

// Configuración Modbus Master
#define SLAVE_ID 1
#define RXD2 16
#define TXD2 17
#define BAUDRATE 9600

// Timer para envío de datos
unsigned long lastModbusTime = 0;
const unsigned long MODBUS_INTERVAL = 5000; // Cada 5s leer
unsigned long startTime = 0;

// Almacenamiento de logs
const int MAX_LOGS = 10;
String logEntries[MAX_LOGS];
int logIndex = 0;

// Estructura de datos 1P2W
struct {
    float ua, ia, fa, pfa, pa, qa, sa;
    float utha, itha;
    uint32_t epa, eqa, esa;
} data1p2w;

void addLog(String message, bool isError = false) {
  time_t now = time(nullptr);
  struct tm timeinfo;
  if (localtime_r(&now, &timeinfo)) {
    char timestamp[20];
    strftime(timestamp, sizeof(timestamp), "%H:%M:%S", &timeinfo);
    
    String logClass = isError ? "log-entry log-error" : "log-entry";
    String spanClass = isError ? "log-error" : "log-success";
    
    String logEntry = "<div class='" + logClass + "'>";
    logEntry += "<span class='log-time'>[" + String(timestamp) + "]</span> ";
    logEntry += "<span class='" + spanClass + "'>" + message + "</span>";
    logEntry += "</div>";
    
    logEntries[logIndex] = logEntry;
    logIndex = (logIndex + 1) % MAX_LOGS;
  }
}

// Auxiliares de conversión
float modbusToFloat(uint16_t* regs) {
    uint32_t val = (uint32_t)regs[0] << 16 | regs[1];
    float f;
    memcpy(&f, &val, 4);
    return f;
}

uint32_t modbusToUInt32(uint16_t* regs) {
    return (uint32_t)regs[0] << 16 | regs[1];
}

// Buffer global para guardar resultados temporales de Modbus
uint16_t modbusRegs[24]; // 12 variables x 2 registros
int pendingAnswers = 0;

void enviarDatos() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure *client = new WiFiClientSecure;
  if (client) {
    client->setInsecure();
    HTTPClient http;
    http.begin(*client, API_ENDPOINT);
    http.addHeader("Content-Type", "application/json");

    JsonDocument doc;
    time_t now = time(nullptr);
    struct tm timeinfo;
    char timestamp[30] = "2025-01-01T00:00:00-03:00";
    if (localtime_r(&now, &timeinfo)) {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S-03:00", &timeinfo);
    }
    
    doc["device_uid"] = DEVICE_UID;
    doc["ts"] = timestamp;
    doc["ua"] = data1p2w.ua;
    
    Serial.printf("[API] Enviando datos con Timestamp: %s\n", timestamp);

    doc["ia"] = data1p2w.ia;
    doc["fa"] = data1p2w.fa;
    doc["pfa"] = data1p2w.pfa;
    doc["pa"] = data1p2w.pa;
    doc["qa"] = data1p2w.qa;
    doc["sa"] = data1p2w.sa;
    doc["utha"] = data1p2w.utha;
    doc["itha"] = data1p2w.itha;
    doc["epa"] = data1p2w.epa;
    doc["eqa"] = data1p2w.eqa;
    doc["esa"] = data1p2w.esa;

    String jsonString;
    serializeJson(doc, jsonString);
    int httpResponseCode = http.POST(jsonString);

    if (httpResponseCode > 0) {
      addLog("✓ API OK: " + String(httpResponseCode));
    } else {
      addLog("✗ API Error: " + String(httpResponseCode), true);
    }

    http.end();
    delete client;
  }
}

// Direcciones ME631
const uint16_t addresses[] = {2147, 2139, 2022, 2000, 2161, 2169, 2177, 2113, 2057, 4006, 4030, 4054};
int currentStep = 0;
int successfulReads = 0; // Contador de éxitos por secuencia
bool waitingForResponse = false;
unsigned long lastRequestTime = 0;

// Callback estático para evitar problemas de memoria
bool cbRead(Modbus::ResultCode event, uint16_t transactionId, void* data) {
    waitingForResponse = false; // Liberar para el siguiente paso en loop()
    
    int stepId = currentStep;

    if (event == Modbus::EX_SUCCESS) {
        successfulReads++; // Incrementar contador de éxitos
        uint16_t* regs = &modbusRegs[stepId * 2];
        switch(stepId) {
            case 0: data1p2w.ua = modbusToFloat(regs); Serial.printf("  [%d] Ua:   %.1f V\n", stepId, data1p2w.ua); break;
            case 1: data1p2w.ia = modbusToFloat(regs); Serial.printf("  [%d] Ia:   %.2f A\n", stepId, data1p2w.ia); break;
            case 2: data1p2w.fa = modbusToFloat(regs); Serial.printf("  [%d] Freq: %.2f Hz\n", stepId, data1p2w.fa); break;
            case 3: data1p2w.pfa = modbusToFloat(regs); Serial.printf("  [%d] PF:   %.3f\n", stepId, data1p2w.pfa); break;
            case 4: data1p2w.pa = modbusToFloat(regs); Serial.printf("  [%d] P:    %.2f kW\n", stepId, data1p2w.pa); break;
            case 5: data1p2w.qa = modbusToFloat(regs); break;
            case 6: data1p2w.sa = modbusToFloat(regs); break;
            case 7: data1p2w.utha = modbusToFloat(regs); break;
            case 8: data1p2w.itha = modbusToFloat(regs); break;
            case 9: data1p2w.epa = modbusToUInt32(regs); Serial.printf("  [%d] Ep:   %u kWh\n", stepId, data1p2w.epa); break;
            case 10: data1p2w.eqa = modbusToUInt32(regs); break;
            case 11: data1p2w.esa = modbusToUInt32(regs); break;
        }
    } else {
        Serial.printf("  [%d] Error Addr %u: 0x%02X\n", stepId, addresses[stepId], event);
    }
    
    currentStep++; // Avanzar al siguiente registro
    return true;
}

void leerModbus() {
    if (pendingAnswers != 0) return;
    currentStep = 0;
    successfulReads = 0; // Resetear contador al iniciar
    pendingAnswers = 1;
    waitingForResponse = false;
    Serial.println("\n[Modbus] Iniciando secuencia ME631...");
}

void iniciarPortal() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
    String html = String(CONFIG_PAGE);
    html.replace("%FW_NAME%", FW_NAME);
    html.replace("%FW_VERSION%", FW_VERSION);
    html.replace("%IP_ADDRESS%", WiFi.localIP().toString());
    html.replace("%DEVICE_ID%", String(DEVICE_ID));
    
    unsigned long uptimeSeconds = (millis() - startTime) / 1000;
    String uptime = String(uptimeSeconds / 3600) + "h " + String((uptimeSeconds % 3600) / 60) + "m";
    html.replace("%UPTIME%", uptime);
    
    String logsHtml = "";
    for (int i = 0; i < MAX_LOGS; i++) {
      int idx = (logIndex + i) % MAX_LOGS;
      if (logEntries[idx] != "") logsHtml += logEntries[idx];
    }
    html.replace("%LOG_ENTRIES%", logsHtml);
    req->send(200, "text/html", html);
  });

  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest *req) {
    String json = "{\"uab\":" + String(data1p2w.ua, 1) + ",\"ia\":" + String(data1p2w.ia, 1) + "}";
    req->send(200, "application/json", json);
  });

  server.begin();
}

void setup() {
  startTime = millis();
  Serial.begin(115200);
  delay(100);
  
  // Configurar Modbus Master en Serial2
  Serial2.begin(BAUDRATE, SERIAL_8N1, RXD2, TXD2);
  mb.begin(&Serial2);
  mb.master();

  WiFi.mode(WIFI_STA);
  wm.autoConnect("OrionEnergy-Setup");
  configTime(-3 * 3600, 0, "pool.ntp.org");
  
  iniciarPortal();
  addLog("Master 1P2W iniciado");
  lastModbusTime = millis(); // Evitar lectura inmediata si WiFi tardó mucho
}

void loop() {
  mb.task();
  unsigned long currentTime = millis();
  
  // Máquina de Estados Modbus
  if (pendingAnswers == 1) {
    if (!waitingForResponse) {
      if (currentStep < 12) {
        // Enviar siguiente petición
        if (mb.readHreg(SLAVE_ID, addresses[currentStep], &modbusRegs[currentStep * 2], 2, cbRead, currentStep)) {
          waitingForResponse = true;
          lastRequestTime = currentTime;
        } else {
          Serial.printf("! Error al encolar paso #%d\n", currentStep);
          // Reintentará en el próximo loop
        }
      } else {
        // Secuencia terminada satisfactoriamente
        if (successfulReads == 0) {
          Serial.println("! FALLO TOTAL COMUNICACIÓN: Seteando TODO a 0");
          data1p2w.ua = 0; data1p2w.ia = 0; data1p2w.fa = 0; data1p2w.pfa = 0;
          data1p2w.pa = 0; data1p2w.qa = 0; data1p2w.sa = 0;
          data1p2w.utha = 0; data1p2w.itha = 0;
          data1p2w.epa = 0; data1p2w.eqa = 0; data1p2w.esa = 0;
        } else {
          Serial.println("--- Secuencia Completa ---");
        }
        enviarDatos();
        pendingAnswers = 0;
      }
    } else {
      // Timeout de seguridad por si el callback no vuelve
      if (currentTime - lastRequestTime > 1500) {
        Serial.printf("! Timeout en paso #%d\n", currentStep);
        waitingForResponse = false;
        currentStep++; // Saltar al siguiente para no trabar la secuencia
      }
    }
  }

  // Timer para iniciar secuencia cada 5 segundos
  if (currentTime - lastModbusTime >= MODBUS_INTERVAL) {
    if (pendingAnswers == 0) {
      leerModbus();
      lastModbusTime = currentTime;
    }
  }
}
