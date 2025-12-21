#include <Arduino.h>
#include <ModbusRTU.h>

// ========================================
// CONFIGURACIÓN MODBUS SLAVE (ME631 Simulator)
// ========================================

#define RXD2 16
#define TXD2 17
#define SLAVE_ID 1
#define BAUDRATE 9600

ModbusRTU mb;

// ========================================
// VARIABLES DE SIMULACIÓN (1P2W)
// ========================================

float current_ua = 220.0;
float current_ia = 5.0;
float current_fa = 50.0;
float current_pfa = 0.95;
float current_pa = 0.0;
float current_qa = 0.0;
float current_sa = 0.0;
float current_utha = 1.2;
float current_itha = 2.5;

// Energías (UInt32)
uint32_t current_epa = 1000;
uint32_t current_eqa = 200;
uint32_t current_esa = 1050;

// ========================================
// FUNCIONES AUXILIARES MODBUS (32-bit)
// ========================================

void writeFloat32(uint16_t reg, float val) {
    uint32_t data;
    memcpy(&data, &val, 4);
    // Big-endian: High word first
    mb.Hreg(reg, (uint16_t)(data >> 16));
    mb.Hreg(reg + 1, (uint16_t)(data & 0xFFFF));
}

void writeUInt32(uint16_t reg, uint32_t val) {
    // Big-endian: High word first
    mb.Hreg(reg, (uint16_t)(val >> 16));
    mb.Hreg(reg + 1, (uint16_t)(val & 0xFFFF));
}

void addHreg32(uint16_t reg) {
    mb.addHreg(reg);
    mb.addHreg(reg + 1);
}

// ========================================
// LÓGICA DE SIMULACIÓN
// ========================================

void actualizarSimulacion() {
    // Variaciones aleatorias suaves
    current_ua += (random(-5, 6) / 10.0);
    if (current_ua < 180.0) current_ua = 180.0;
    if (current_ua > 250.0) current_ua = 250.0;

    current_ia += (random(-20, 21) / 100.0);
    if (current_ia < 0.1) current_ia = 0.1;
    if (current_ia > 100.0) current_ia = 100.0;

    current_fa = 50.0 + (random(-5, 6) / 100.0);
    current_pfa = 0.92 + (random(-2, 3) / 100.0);
    
    current_utha = 1.0 + (random(0, 10) / 10.0);
    current_itha = 2.0 + (random(0, 20) / 10.0);

    // Cálculos de potencia
    current_pa = current_ua * current_ia * current_pfa / 1000.0; // kW
    current_sa = current_ua * current_ia / 1000.0; // kVA
    float qa_sq = (current_sa * current_sa) - (current_pa * current_pa);
    current_qa = (qa_sq > 0) ? sqrt(qa_sq) : 0.0; // kVAR

    // Simular acumulación de energía (muy simplificado)
    static unsigned long lastEnergyUpdate = 0;
    if (millis() - lastEnergyUpdate > 10000) { // Cada 10s
        lastEnergyUpdate = millis();
        current_epa += 1; 
        current_eqa += 1;
        current_esa += 1;
    }

    // Escribir en registros Modbus
    writeFloat32(2147, current_ua);   // ua
    writeFloat32(2139, current_ia);   // ia
    writeFloat32(2022, current_fa);   // fa
    writeFloat32(2000, current_pfa);  // pfa
    writeFloat32(2161, current_pa);   // pa
    writeFloat32(2169, current_qa);   // qa
    writeFloat32(2177, current_sa);   // sa
    writeFloat32(2113, current_utha); // utha
    writeFloat32(2057, current_itha); // itha
    
    writeUInt32(4006, current_epa);   // epa
    writeUInt32(4030, current_eqa);   // eqa
    writeUInt32(4054, current_esa);   // esa

    Serial.printf("[SIM] U=%.1fV, I=%.2fA, P=%.2fkW, F=%.2fHz\n", 
                  current_ua, current_ia, current_pa, current_fa);
}

// ========================================
// SETUP & LOOP
// ========================================

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n================================");
    Serial.println("ME631 SLAVE SIMULATOR (1P2W)");
    Serial.println("================================");

    Serial2.begin(BAUDRATE, SERIAL_8N1, RXD2, TXD2);
    mb.begin(&Serial2);
    mb.slave(SLAVE_ID);
    
    // Configurar registros holding (2 registros por variable de 32 bits)
    addHreg32(2147); // ua
    addHreg32(2139); // ia
    addHreg32(2022); // fa
    addHreg32(2000); // pfa
    addHreg32(2161); // pa
    addHreg32(2169); // qa
    addHreg32(2177); // sa
    addHreg32(2113); // utha
    addHreg32(2057); // itha
    addHreg32(4006); // epa
    addHreg32(4030); // eqa
    addHreg32(4054); // esa

    Serial.println("✓ Esclavo iniciado ID: " + String(SLAVE_ID));
    Serial.println("✓ Registros ME631 configurados");
}

void loop() {
    mb.task();
    
    static unsigned long lastUpdate = 0;
    if (millis() - lastUpdate > 2000) {
        lastUpdate = millis();
        actualizarSimulacion();
    }
    
    yield();
}
