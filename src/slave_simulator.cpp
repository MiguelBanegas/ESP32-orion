#include <Arduino.h>
#include <ModbusRTU.h>

// ========================================
// CONFIGURACIÓN MODBUS SLAVE
// ========================================

// Pines UART2 del ESP32
#define RXD2 16
#define TXD2 17

#define SLAVE_ID 1
#define BAUDRATE 9600

ModbusRTU mb;

// ========================================
// FUNCIONES DE SIMULACIÓN (Portadas de main.cpp)
// ========================================

// Variables globales para mantener el estado
float last_v1 = 220.0, last_v2 = 220.0, last_v3 = 220.0;
float last_i1 = 0.0, last_i2 = 0.0, last_i3 = 0.0;

// Voltajes trifásicos (Rango 0-400V, base aprox 220V)
float updateUab() {
  last_v1 += (random(-20, 21) / 10.0); // Variación un poco más amplia
  if (last_v1 < 0.0) last_v1 = 0.0;
  if (last_v1 > 400.0) last_v1 = 400.0;
  return last_v1;
}

float updateUbc() {
  last_v2 += (random(-20, 21) / 10.0);
  if (last_v2 < 0.0) last_v2 = 0.0;
  if (last_v2 > 400.0) last_v2 = 400.0;
  return last_v2;
}

float updateUca() {
  last_v3 += (random(-20, 21) / 10.0);
  if (last_v3 < 0.0) last_v3 = 0.0;
  if (last_v3 > 400.0) last_v3 = 400.0;
  return last_v3;
}

// Corrientes trifásicas (Rango 0-500A)
// Regla: Si la tensión es 0, la corriente DEBE ser 0.
float updateIa() {
  if (last_v1 <= 0.1) {
    last_i1 = 0.0;
  } else {
    last_i1 += (random(-50, 51) / 10.0); // Variación más dinámica para el rango 500
    if (last_i1 < 0.0) last_i1 = 0.0;
    if (last_i1 > 500.0) last_i1 = 500.0;
  }
  return last_i1;
}

float updateIb() {
  if (last_v2 <= 0.1) {
    last_i2 = 0.0;
  } else {
    last_i2 += (random(-50, 51) / 10.0);
    if (last_i2 < 0.0) last_i2 = 0.0;
    if (last_i2 > 500.0) last_i2 = 500.0;
  }
  return last_i2;
}

float updateIc() {
  if (last_v3 <= 0.1) {
    last_i3 = 0.0;
  } else {
    last_i3 += (random(-50, 51) / 10.0);
    if (last_i3 < 0.0) last_i3 = 0.0;
    if (last_i3 > 500.0) last_i3 = 500.0;
  }
  return last_i3;
}

// ========================================
// SETUP
// ========================================

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n================================");
  Serial.println("ORION SLAVE SIMULATOR");
  Serial.println("================================");

  // Configurar UART2
  Serial2.begin(BAUDRATE, SERIAL_8N1, RXD2, TXD2);
  
  // Inicializar Modbus
  mb.begin(&Serial2);
  mb.slave(SLAVE_ID);
  
  // Configurar registros
  // Voltajes (x10)
  mb.addHreg(10); // Uab
  mb.addHreg(11); // Ubc
  mb.addHreg(12); // Uca
  
  // Corrientes (x100)
  mb.addHreg(13); // Ia
  mb.addHreg(14); // Ib
  mb.addHreg(15); // Ic
  
  // Potencias (x1)
  mb.addHreg(16); // Psum
  mb.addHreg(17); // Qsum
  mb.addHreg(18); // Ssum
  
  Serial.println("✓ Esclavo iniciado ID: " + String(SLAVE_ID));
  Serial.println("✓ Registros 10-18 configurados");
}

// ========================================
// LOOP
// ========================================

void loop() {
  // Procesar Modbus
  mb.task();
  
  static unsigned long lastUpdate = 0;
  static int updateCounter = 0;
  
  // Actualizar valores simulados cada 2 segundos
  if (millis() - lastUpdate > 2000) {
    lastUpdate = millis();
    updateCounter++;
    
    // Lógica de ciclos solicitada:
    // 1-10: Normal (~220V)
    // 11-20: Nulo (0V)
    // 21-30: Normal (~220V)
    // 31-40: Máximo (400V)
    
    int cyclePos = updateCounter % 40;
    if (cyclePos == 0) cyclePos = 40; // Ajuste para que el % no de 0 al final

    if (cyclePos > 10 && cyclePos <= 20) {
      if (cyclePos == 11) Serial.println("\n[CICLO] >>> Iniciando 10 registros de 0V");
      last_v1 = last_v2 = last_v3 = 0.0;
    } 
    else if (cyclePos > 30 && cyclePos <= 40) {
      if (cyclePos == 31) Serial.println("\n[CICLO] >>> Iniciando 10 registros de 400V");
      last_v1 = last_v2 = last_v3 = 400.0;
    } 
    else {
      if (cyclePos == 1 || cyclePos == 21) {
        Serial.println("\n[CICLO] >>> Iniciando 10 registros de valor NORMAL (~220V)");
        // Reset a base 220 antes de empezar a variar
        last_v1 = 220.0; last_v2 = 220.0; last_v3 = 220.0;
      }
      updateUab(); 
      updateUbc(); 
      updateUca();
    }

    // Actualizar registros Modbus con los valores calculados/forzados
    mb.Hreg(10, (uint16_t)(last_v1 * 10));
    mb.Hreg(11, (uint16_t)(last_v2 * 10));
    mb.Hreg(12, (uint16_t)(last_v3 * 10));
    
    // Las corrientes dependen de la tensión (si v=0, i=0)
    mb.Hreg(13, (uint16_t)(updateIa() * 100));
    mb.Hreg(14, (uint16_t)(updateIb() * 100));
    mb.Hreg(15, (uint16_t)(updateIc() * 100));
    
    // Calcular Potencias (x1)
    float vAvg = (last_v1 + last_v2 + last_v3) / 3.0;
    float iAvg = (last_i1 + last_i2 + last_i3) / 3.0;
    float sSum = 1.732 * vAvg * iAvg;
    float pSum = sSum * 0.92;
    float qSum = sqrt(sSum * sSum - pSum * pSum);
    
    mb.Hreg(16, (uint16_t)pSum);
    mb.Hreg(17, (uint16_t)qSum);
    mb.Hreg(18, (uint16_t)sSum);
    
    Serial.printf("[%lu] #%d Vavg=%.1fV, Iavg=%.2fA -> P=%.0fW\n", 
                  millis(), updateCounter, vAvg, iAvg, pSum);
  }
  
  yield();
}
