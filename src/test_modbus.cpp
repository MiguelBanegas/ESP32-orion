#include <Arduino.h>
#include <ModbusRTU.h>

// ========================================
// CONFIGURACIÓN MODBUS RTU
// ========================================

// Pines UART2 del ESP32
#define RXD2 16  // GPIO16 - Conectar a TXD del módulo TTL-RS485
#define TXD2 17  // GPIO17 - Conectar a RXD del módulo TTL-RS485
// Nota: El módulo TTL-RS485 maneja automáticamente la dirección (no necesita DE/RE)

// Configuración Modbus
#define SLAVE_ID 1        // ID del esclavo en el simulador
#define BAUDRATE 9600     // Velocidad de comunicación
#define TIMEOUT_MS 1000   // Timeout para respuestas

// Registros de prueba simples (Holding Registers)
#define REG_TEST_1 3 // Registro 0: Valor de prueba 1
#define REG_TEST_2 4  // Registro 1: Valor de prueba 2
#define REG_TEST_3 5  // Registro 2: Valor de prueba 3

// ========================================
// VARIABLES GLOBALES
// ========================================

ModbusRTU mb;
uint16_t registrosLeidos[3];
bool lecturaExitosa = false;

// ========================================
// CALLBACK MODBUS
// ========================================

bool cbRead(Modbus::ResultCode event, uint16_t transactionId, void* data) {
  if (event == Modbus::EX_SUCCESS) {
    Serial.println("✓ Lectura exitosa!");
    lecturaExitosa = true;
  } else {
    Serial.print("✗ Error en lectura: ");
    switch(event) {
      case Modbus::EX_TIMEOUT:
        Serial.println("TIMEOUT - No hay respuesta del esclavo");
        Serial.println("  → Verifica la conexión física RS485");
        Serial.println("  → Verifica que el simulador esté en COM6");
        break;
      case Modbus::EX_ILLEGAL_ADDRESS:
        Serial.println("DIRECCIÓN ILEGAL - Registro no existe");
        break;
      case Modbus::EX_ILLEGAL_VALUE:
        Serial.println("VALOR ILEGAL");
        break;
      case Modbus::EX_SLAVE_FAILURE:
        Serial.println("FALLO DEL ESCLAVO");
        break;
      default:
        Serial.print("Código de error: ");
        Serial.println(event, HEX);
        Serial.println("  → Verifica el baudrate (debe ser 9600)");
        Serial.println("  → Verifica las conexiones A y B del RS485");
        break;
    }
    lecturaExitosa = false;
  }
  return true;
}

// ========================================
// SETUP
// ========================================

void setup() {
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("\n================================");
  Serial.println("Modbus RTU Test - Orion Energy");
  Serial.println("================================\n");
  
  // Configurar UART2 para Modbus
  Serial2.begin(BAUDRATE, SERIAL_8N1, RXD2, TXD2);
  
  // Inicializar Modbus RTU Master
  mb.begin(&Serial2);
  mb.master();
  
  Serial.println("✓ Modbus RTU Master iniciado");
  Serial.println("\nConfiguración:");
  Serial.print("  TX (→RXD módulo): GPIO");
  Serial.println(TXD2);
  Serial.print("  RX (←TXD módulo): GPIO");
  Serial.println(RXD2);
  Serial.println("  Control dirección: Automático (módulo TTL-RS485)");
  Serial.print("  Baudrate: ");
  Serial.println(BAUDRATE);
  Serial.print("  Slave ID: ");
  Serial.println(SLAVE_ID);
  Serial.println("\n================================");
  Serial.println("INSTRUCCIONES DE CONFIGURACIÓN");
  Serial.println("================================");
  Serial.println("\n1. Configurar Modbus Slave:");
  Serial.println("   - Puerto: COM6");
  Serial.println("   - Baudrate: 9600");
  Serial.println("   - Data bits: 8");
  Serial.println("   - Parity: None");
  Serial.println("   - Stop bits: 1");
  Serial.println("   - Slave ID: 1");
  Serial.println("\n2. Configurar registros de prueba:");
  Serial.println("   - Tipo: Holding Registers (Function 03)");
  Serial.println("   - Registro 0: 100");
  Serial.println("   - Registro 1: 200");
  Serial.println("   - Registro 2: 300");
  Serial.println("\n3. Conexión Hardware:");
  Serial.println("   ESP32 → Módulo TTL-RS485:");
  Serial.println("   - ESP32 3.3V   → VCC del módulo");
  Serial.println("   - ESP32 GPIO17 → RXD del módulo (cruzado)");
  Serial.println("   - ESP32 GPIO16 → TXD del módulo (cruzado)");
  Serial.println("   - ESP32 GND    → GND del módulo");
  Serial.println("   Módulo TTL-RS485 → Adaptador COM6:");
  Serial.println("   - Borne A del módulo → A del adaptador COM6");
  Serial.println("   - Borne B del módulo → B del adaptador COM6");
  Serial.println("\n================================");
  Serial.println("Iniciando pruebas en 5 segundos...");
  Serial.println("================================\n");
  delay(5000);
}

// ========================================
// LOOP
// ========================================

void loop() {
  static unsigned long lastRead = 0;
  static int testCycle = 0;
  
  // Procesar tareas Modbus
  mb.task();
  
  // Leer registros cada 5 segundos
  if (millis() - lastRead > 5000) {
    lastRead = millis();
    testCycle++;
    
    Serial.println("\n----------------------------------------");
    Serial.print("Ciclo de prueba #");
    Serial.println(testCycle);
    Serial.println("----------------------------------------");
    
    // Timestamp
    unsigned long uptime = millis() / 1000;
    Serial.print("[");
    Serial.print(uptime / 60);
    Serial.print("m ");
    Serial.print(uptime % 60);
    Serial.print("s] ");
    
    Serial.println("Solicitando lectura de 3 registros...");
    Serial.print("  Slave ID: ");
    Serial.print(SLAVE_ID);
    Serial.print(" | Registro inicial: ");
    Serial.print(REG_TEST_1);
    Serial.print(" | Cantidad: 3\n");
    
    // Leer 3 registros consecutivos (0, 1, 2)
    lecturaExitosa = false;
    if (!mb.readHreg(SLAVE_ID, REG_TEST_1, registrosLeidos, 3, cbRead)) {
      Serial.println("✗ Error al enviar solicitud Modbus");
    } else {
      Serial.println("→ Solicitud enviada, esperando respuesta...");
      
      // Esperar respuesta (con timeout)
      unsigned long startWait = millis();
      while (!lecturaExitosa && (millis() - startWait < TIMEOUT_MS)) {
        mb.task();
        yield();
      }
      
      // Mostrar resultados
      if (lecturaExitosa) {
        Serial.println("\n✓ DATOS RECIBIDOS:");
        Serial.println("  ┌─────────────┬─────────┬─────────┐");
        Serial.println("  │  Registro   │  Valor  │  Hex    │");
        Serial.println("  ├─────────────┼─────────┼─────────┤");
        
        for (int i = 0; i < 3; i++) {
          Serial.print("  │      ");
          Serial.print(i);
          Serial.print("      │  ");
          if (registrosLeidos[i] < 1000) Serial.print(" ");
          if (registrosLeidos[i] < 100) Serial.print(" ");
          if (registrosLeidos[i] < 10) Serial.print(" ");
          Serial.print(registrosLeidos[i]);
          Serial.print("   │  0x");
          if (registrosLeidos[i] < 0x1000) Serial.print("0");
          if (registrosLeidos[i] < 0x100) Serial.print("0");
          if (registrosLeidos[i] < 0x10) Serial.print("0");
          Serial.print(registrosLeidos[i], HEX);
          Serial.println("  │");
        }
        Serial.println("  └─────────────┴─────────┴─────────┘");
        
        // Verificar valores esperados
        Serial.println("\n  Verificación:");
        if (registrosLeidos[0] == 100 && registrosLeidos[1] == 200 && registrosLeidos[2] == 300) {
          Serial.println("  ✓ Valores coinciden con la configuración esperada");
        } else {
          Serial.println("  ⚠ Valores diferentes a los esperados (100, 200, 300)");
          Serial.println("  → Verifica la configuración de registros en Modbus Slave");
        }
      }
    }
  }
  
  delay(10);
}
