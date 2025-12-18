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
const char* API_ENDPOINT = "https://api.orion.mabcontrol.ar/api/energy";
const int DEVICE_ID = 1;

// Configuración Modbus Master
#define SLAVE_ID 1
#define RXD2 16
#define TXD2 17
#define BAUDRATE 9600

// Timer para envío de datos
unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 5000; // 5 segundos
unsigned long lastModbusTime = 0;
const unsigned long MODBUS_INTERVAL = 5000; // Leer Modbus cada 5 segundos
unsigned long startTime = 0;

// Almacenamiento de logs
const int MAX_LOGS = 10;
String logEntries[MAX_LOGS];
int logIndex = 0;

// Valores actuales (leídos de Modbus)
float currentUab = 0.0, currentUbc = 0.0, currentUca = 0.0;
float currentIa = 0.0, currentIb = 0.0, currentIc = 0.0;
float currentPsum = 0.0, currentQsum = 0.0, currentSsum = 0.0;

void addLog(String message, bool isError = false) {
  time_t now = time(nullptr);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);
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

// Callback para lectura Modbus
uint16_t res[9]; // Buffer para resultados (reg 10 al 18)
bool cbRead(Modbus::ResultCode event, uint16_t transactionId, void* data) {
  if (event != Modbus::EX_SUCCESS) {
    Serial.printf("✗ Error Modbus: 0x%02X\n", event);
    addLog("Error Modbus: " + String(event), true);
    
    // Resetear valores a 0 en caso de error
    currentUab = currentUbc = currentUca = 0.0;
    currentIa = currentIb = currentIc = 0.0;
    currentPsum = currentQsum = currentSsum = 0.0;
  } else {
    // Escalar valores según el contrato del Esclavo
    currentUab = res[0] / 10.0;
    currentUbc = res[1] / 10.0;
    currentUca = res[2] / 10.0;
    
    currentIa = res[3] / 100.0;
    currentIb = res[4] / 100.0;
    currentIc = res[5] / 100.0;
    
    currentPsum = (float)res[6];
    currentQsum = (float)res[7];
    currentSsum = (float)res[8];
    
    Serial.printf("✓ Modbus OK: Uab=%.1fV, Ia=%.2fA, P=%.0fW\n", currentUab, currentIa, currentPsum);
  }
  return true;
}

void leerModbus() {
  if (!mb.slave()) {
    // Leer 9 registros holding empezando en el 10
    mb.readHreg(SLAVE_ID, 10, res, 9, cbRead);
  }
}

void enviarDatos() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi desconectado. No se pueden enviar datos.");
    return;
  }

  WiFiClientSecure *client = new WiFiClientSecure;
  if (client) {
    client->setInsecure();
    HTTPClient http;
    http.begin(*client, API_ENDPOINT);
    http.addHeader("Content-Type", "application/json");

    JsonDocument doc;
    time_t now = time(nullptr);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    char timestamp[30];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S-03:00", &timeinfo);
    
    doc["device_id"] = DEVICE_ID;
    doc["ts"] = timestamp;
    doc["uab"] = currentUab;
    doc["ubc"] = currentUbc;
    doc["uca"] = currentUca;
    doc["ia"] = currentIa;
    doc["ib"] = currentIb;
    doc["ic"] = currentIc;
    doc["psum"] = currentPsum;
    doc["qsum"] = currentQsum;
    doc["ssum"] = currentSsum;

    String jsonString;
    serializeJson(doc, jsonString);
    int httpResponseCode = http.POST(jsonString);

    if (httpResponseCode > 0) {
      addLog("✓ API POST: " + String(httpResponseCode), false);
    } else {
      addLog("✗ API Error: " + String(httpResponseCode), true);
    }

    http.end();
    delete client;
  }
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
    String json = "{\"uab\":" + String(currentUab, 1) + ",\"ia\":" + String(currentIa, 1) + "}";
    req->send(200, "application/json", json);
  });

  server.begin();
}

void setup() {
  startTime = millis();
  Serial.begin(115200);
  
  // Configurar Modbus Master en Serial2
  Serial2.begin(BAUDRATE, SERIAL_8N1, RXD2, TXD2);
  mb.begin(&Serial2);
  mb.master();

  WiFi.mode(WIFI_STA);
  wm.autoConnect("OrionEnergy-Setup");
  configTime(-3 * 3600, 0, "pool.ntp.org");
  
  iniciarPortal();
  Serial.println("---------------------------------------");
  Serial.print("Servidor iniciado en: http://");
  Serial.println(WiFi.localIP());
  Serial.println("---------------------------------------");
  addLog("Master iniciado");
}

void loop() {
  mb.task();
  unsigned long currentTime = millis();
  
  // Leer Modbus cada 5 segundos
  if (currentTime - lastModbusTime >= MODBUS_INTERVAL) {
    leerModbus();
    lastModbusTime = currentTime;
  }

  // Enviar a API cada 30 segundos
  if (currentTime - lastSendTime >= SEND_INTERVAL) {
    enviarDatos();
    lastSendTime = currentTime;
  }
}
