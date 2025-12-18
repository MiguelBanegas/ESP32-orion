#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <ESP8266WebServer.h> // Usamos la librería estándar en lugar de Async
#include <ArduinoJson.h>
#include <time.h>

#include "version.h"
#include "web.h"

// NOTA IMPORTANTE PARA ARDUINO IDE:
// Instalar las siguientes librerías desde el Gestor de Librerías:
// 1. "ArduinoJson" de Benoit Blanchon (Versión 7.x)
// 2. "WiFiManager" de tzapu
// (ESP8266WebServer viene con el soporte de placa ESP8266, no necesita instalarse aparte)

ESP8266WebServer server(8080);
WiFiManager wm;

// Configuración API
const char* API_ENDPOINT = "https://api.orion.mabcontrol.ar/api/energy";
const int DEVICE_ID = 1;

// Timers
unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 5000; // Sincronizado a 5 segundos como en ESP32
unsigned long startTime = 0; // Para calcular uptime

// Almacenamiento de logs (últimos 10 registros)
const int MAX_LOGS = 10;
String logEntries[MAX_LOGS];
int logIndex = 0;

// Valores actuales de sensores (para gráficos)
float currentUab = 0.0;
float currentIa = 0.0;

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

// =======================
// Funciones de simulación de sensores (valores realistas variables)
// =======================

// Voltajes trifásicos (380V nominal con variación)
float leerUab() {
  static float baseVolt = 380.5;
  baseVolt += random(-10, 11) / 10.0; // Variación de ±1V
  if (baseVolt < 375.0) baseVolt = 375.0;
  if (baseVolt > 385.0) baseVolt = 385.0;
  return baseVolt;
}

float leerUbc() {
  static float baseVolt = 381.2;
  baseVolt += random(-10, 11) / 10.0;
  if (baseVolt < 375.0) baseVolt = 375.0;
  if (baseVolt > 385.0) baseVolt = 385.0;
  return baseVolt;
}

float leerUca() {
  static float baseVolt = 379.8;
  baseVolt += random(-10, 11) / 10.0;
  if (baseVolt < 375.0) baseVolt = 375.0;
  if (baseVolt > 385.0) baseVolt = 385.0;
  return baseVolt;
}

// Corrientes trifásicas (12A nominal con variación)
float leerIa() {
  static float baseCurr = 12.3;
  baseCurr += random(-8, 9) / 10.0; // Variación de ±0.8A
  if (baseCurr < 10.0) baseCurr = 10.0;
  if (baseCurr > 15.0) baseCurr = 15.0;
  return baseCurr;
}

float leerIb() {
  static float baseCurr = 11.9;
  baseCurr += random(-8, 9) / 10.0;
  if (baseCurr < 10.0) baseCurr = 10.0;
  if (baseCurr > 15.0) baseCurr = 15.0;
  return baseCurr;
}

float leerIc() {
  static float baseCurr = 12.1;
  baseCurr += random(-8, 9) / 10.0;
  if (baseCurr < 10.0) baseCurr = 10.0;
  if (baseCurr > 15.0) baseCurr = 15.0;
  return baseCurr;
}

// Potencias
float leerPsum() {
  // Potencia activa total (7200W nominal)
  static float basePower = 7200.5;
  basePower += random(-50, 51) / 10.0; // Variación de ±5W
  if (basePower < 7000.0) basePower = 7000.0;
  if (basePower > 7500.0) basePower = 7500.0;
  return basePower;
}

float leerQsum() {
  // Potencia reactiva total (1300VAR nominal)
  static float basePower = 1300.2;
  basePower += random(-30, 31) / 10.0; // Variación de ±3VAR
  if (basePower < 1200.0) basePower = 1200.0;
  if (basePower > 1400.0) basePower = 1400.0;
  return basePower;
}

float leerSsum() {
  // Potencia aparente total (7400VA nominal)
  static float basePower = 7400.9;
  basePower += random(-50, 51) / 10.0; // Variación de ±5VA
  if (basePower < 7200.0) basePower = 7200.0;
  if (basePower > 7600.0) basePower = 7600.0;
  return basePower;
}

// =======================
// Función para enviar datos al API
// =======================

void enviarDatos() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi desconectado. No se pueden enviar datos.");
    return;
  }

  Serial.println("Iniciando conexión HTTPS...");
  
  WiFiClientSecure *client = new WiFiClientSecure;
  if (client) {
    client->setInsecure(); // Permite HTTPS sin verificar certificado SSL
    
    HTTPClient http;
    http.setTimeout(15000); // Timeout HTTP de 15 segundos
    
    Serial.print("Conectando a: ");
    Serial.println(API_ENDPOINT);
    
    if (!http.begin(*client, API_ENDPOINT)) {
      Serial.println("Error: No se pudo iniciar HTTPClient");
      delete client;
      return;
    }
    
    http.addHeader("Content-Type", "application/json");

    // Crear JSON con ArduinoJson
    JsonDocument doc;
    
    // Generar timestamp en formato ISO 8601 (hora local de Argentina)
    time_t now = time(nullptr);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    char timestamp[30];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%S-03:00", &timeinfo);
    
    doc["device_id"] = DEVICE_ID;
    doc["ts"] = timestamp;
    
    // Leer y almacenar valores actuales
    currentUab = leerUab();
    currentIa = leerIa();
    
    doc["uab"] = currentUab;
    doc["ubc"] = leerUbc();
    doc["uca"] = leerUca();
    doc["ia"] = currentIa;
    doc["ib"] = leerIb();
    doc["ic"] = leerIc();
    doc["psum"] = leerPsum();
    doc["qsum"] = leerQsum();
    doc["ssum"] = leerSsum();

    String jsonString;
    serializeJson(doc, jsonString);

    Serial.println("Enviando datos al API:");
    Serial.println(jsonString);

    int httpResponseCode = http.POST(jsonString);

    if (httpResponseCode > 0) {
      Serial.print("✓ Respuesta HTTP: ");
      Serial.println(httpResponseCode);
      String response = http.getString();
      Serial.println(response);
      
      // Agregar al log
      String logMsg = "✓ Envío exitoso - HTTP " + String(httpResponseCode);
      if (response.length() > 0 && response.length() < 50) {
        logMsg += " - " + response;
      }
      addLog(logMsg, false);
    } else {
      Serial.print("✗ Error en POST: ");
      Serial.println(httpResponseCode);
      Serial.print("Descripción: ");
      Serial.println(http.errorToString(httpResponseCode));
      
      // Agregar al log
      String logMsg = "✗ Error en envío - Código: " + String(httpResponseCode);
      addLog(logMsg, true);
    }

    http.end();
    delete client;
  } else {
    Serial.println("Error: No se pudo crear WiFiClientSecure");
  }
}

// =======================
void iniciarPortal() {
  server.on("/", HTTP_GET, []() {
    String html = String(CONFIG_PAGE);
    
    // Reemplazar placeholders
    html.replace("%FW_NAME%", FW_NAME);
    html.replace("%FW_VERSION%", FW_VERSION);
    html.replace("%IP_ADDRESS%", WiFi.localIP().toString());
    html.replace("%DEVICE_ID%", String(DEVICE_ID));
    
    // Calcular uptime
    unsigned long uptimeSeconds = (millis() - startTime) / 1000;
    unsigned long hours = uptimeSeconds / 3600;
    unsigned long minutes = (uptimeSeconds % 3600) / 60;
    unsigned long seconds = uptimeSeconds % 60;
    String uptime = String(hours) + "h " + String(minutes) + "m " + String(seconds) + "s";
    html.replace("%UPTIME%", uptime);
    
    // Generar logs HTML
    String logsHtml = "";
    if (logIndex == 0 && logEntries[0] == "") {
      logsHtml = "<div class='log-entry'><span class='log-info'>No hay registros aún...</span></div>";
    } else {
      for (int i = 0; i < MAX_LOGS; i++) {
        int idx = (logIndex + i) % MAX_LOGS;
        if (logEntries[idx] != "") {
          logsHtml += logEntries[idx];
        }
      }
    }
    html.replace("%LOG_ENTRIES%", logsHtml);
    
    server.send(200, "text/html", html);
  });

  server.on("/config", HTTP_GET, []() {
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  
  server.on("/clear-logs", HTTP_GET, []() {
    for (int i = 0; i < MAX_LOGS; i++) {
      logEntries[i] = "";
    }
    logIndex = 0;
    addLog("Logs limpiados", false);
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  
  server.on("/api/data", HTTP_GET, []() {
    // Endpoint JSON para datos del gráfico
    String json = "{";
    json += "\"uab\":" + String(currentUab, 1) + ",";
    json += "\"ia\":" + String(currentIa, 1) + ",";
    json += "\"timestamp\":\"" + String(millis()) + "\"";
    json += "}";
    server.send(200, "application/json", json);
  });
  
  server.on("/api/status", HTTP_GET, []() {
    // Endpoint JSON para uptime y logs
    String json = "{";
    
    // Calcular uptime
    unsigned long uptimeSeconds = (millis() - startTime) / 1000;
    unsigned long hours = uptimeSeconds / 3600;
    unsigned long minutes = (uptimeSeconds % 3600) / 60;
    unsigned long seconds = uptimeSeconds % 60;
    String uptime = String(hours) + "h " + String(minutes) + "m " + String(seconds) + "s";
    
    json += "\"uptime\":\"" + uptime + "\",";
    json += "\"logsHtml\":\"";
    
    // Agregar logs como HTML escapado
    for (int i = 0; i < MAX_LOGS; i++) {
      int idx = (logIndex + i) % MAX_LOGS;
      if (logEntries[idx] != "") {
        String escapedLog = logEntries[idx];
        escapedLog.replace("\"", "\\\"");
        escapedLog.replace("\n", "");
        escapedLog.replace("\r", "");
        json += escapedLog;
      }
    }
    
    json += "\"}";
    server.send(200, "application/json", json);
  });

  server.on("/change-wifi", HTTP_GET, []() {
    server.send(200, "text/plain", "Reiniciando WiFi...");
    delay(500);
    wm.resetSettings();
    ESP.restart();
  });

  server.begin();
}

// =======================
void setup() {
  startTime = millis(); // Iniciar contador de uptime
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("================================");
  Serial.println(FW_NAME);
  Serial.print("Version: ");
  Serial.println(FW_VERSION);
  Serial.println("================================");

  WiFi.mode(WIFI_STA);

  bool conectado = wm.autoConnect("Orion8266-Setup");

  if (!conectado) {
    Serial.println("No se pudo conectar. Reiniciando...");
    delay(3000);
    ESP.restart();
  }

  Serial.println("WiFi conectado");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // Configurar NTP para obtener hora correcta
  Serial.println("Sincronizando hora con NTP...");
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov"); // GMT-3 (Argentina)
  
  // Esperar a que se sincronice el tiempo
  int retries = 0;
  while (time(nullptr) < 1000000000 && retries < 20) {
    delay(500);
    Serial.print(".");
    retries++;
  }
  Serial.println();
  
  if (time(nullptr) > 1000000000) {
    Serial.println("Hora sincronizada correctamente");
  } else {
    Serial.println("Advertencia: No se pudo sincronizar la hora");
  }

  iniciarPortal();
  Serial.println("---------------------------------------");
  Serial.print("Servidor iniciado en: http://");
  Serial.println(WiFi.localIP());
  Serial.println("---------------------------------------");
}

// =======================
void loop() {
  unsigned long currentTime = millis();
  
  // Atender clientes web (IMPORTANTE para ESP8266WebServer)
  server.handleClient();
  
  // Enviar datos cada 30 segundos
  if (currentTime - lastSendTime >= SEND_INTERVAL) {
    enviarDatos();
    lastSendTime = currentTime;
  }
}
