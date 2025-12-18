# Sketch de Prueba Modbus RTU

## Descripción

Este sketch permite probar la comunicación Modbus RTU entre el ESP32 y un simulador Modbus Slave antes de integrar la funcionalidad al código principal.

## Configuración de Hardware

### Conexiones ESP32 ↔ Adaptador RS485

| ESP32 Pin | Función | Adaptador RS485 |
| --------- | ------- | --------------- |
| GPIO17    | TX      | DI              |
| GPIO16    | RX      | RO              |
| GPIO4     | DE/RE   | DE y RE         |
| GND       | Ground  | GND             |

### Conexiones Adaptador RS485 ↔ Simulador (PC)

| Adaptador RS485 | Cable USB-RS485 (COM6) |
| --------------- | ---------------------- |
| Borne A         | A                      |
| Borne B         | B                      |

## Configuración del Simulador Modbus Slave

1. **Abrir Modbus Slave**
2. **Connection → Connect**:

   - Puerto: `COM6`
   - Baudrate: `9600`
   - Data bits: `8`
   - Parity: `None`
   - Stop bits: `1`

3. **Configurar Slave ID**:

   - Setup → Slave Definition
   - Slave ID: `1`

4. **Configurar Registros de Prueba**:
   - Tipo: `Holding Registers` (Function 03)
   - Dirección `0`: `100`
   - Dirección `1`: `200`
   - Dirección `2`: `300`

## Compilar y Cargar

```powershell
# Navegar al directorio del proyecto
cd c:\Users\pc\Documents\analizador-Orion

# Compilar el sketch de prueba
pio run -e esp32dev-modbus-test

# Cargar al ESP32
pio run -e esp32dev-modbus-test --target upload

# Abrir monitor serial
pio device monitor -e esp32dev-modbus-test
```

## Salida Esperada

Si todo está configurado correctamente, verás:

```
================================
Modbus RTU Test - Orion Energy
================================

✓ Modbus RTU Master iniciado

Configuración:
  TX (DI): GPIO17
  RX (RO): GPIO16
  DE/RE:   GPIO4
  Baudrate: 9600
  Slave ID: 1

----------------------------------------
Ciclo de prueba #1
----------------------------------------
[0m 5s] Solicitando lectura de 3 registros...
  Slave ID: 1 | Registro inicial: 0 | Cantidad: 3
→ Solicitud enviada, esperando respuesta...
✓ Lectura exitosa!

✓ DATOS RECIBIDOS:
  ┌─────────────┬─────────┬─────────┐
  │  Registro   │  Valor  │  Hex    │
  ├─────────────┼─────────┼─────────┤
  │      0      │   100   │  0x0064  │
  │      1      │   200   │  0x00c8  │
  │      2      │   300   │  0x012c  │
  └─────────────┴─────────┴─────────┘

  Verificación:
  ✓ Valores coinciden con la configuración esperada
```

## Troubleshooting

### Error: TIMEOUT

```
✗ Error en lectura: TIMEOUT - No hay respuesta del esclavo
  → Verifica la conexión física RS485
  → Verifica que el simulador esté en COM6
```

**Soluciones**:

- Verificar que el simulador Modbus Slave esté conectado en COM6
- Verificar las conexiones físicas A y B
- Verificar que el Slave ID sea 1
- Verificar que el simulador esté en modo "Connected"

### Error: CRC ERROR

```
✗ Error en lectura: ERROR CRC - Problema de comunicación
  → Verifica el baudrate (debe ser 9600)
  → Verifica las conexiones A y B del RS485
```

**Soluciones**:

- Verificar que el baudrate sea 9600 en ambos lados
- Verificar que no haya cables A y B invertidos
- Verificar la configuración serial (8N1)

### Error: DIRECCIÓN ILEGAL

```
✗ Error en lectura: DIRECCIÓN ILEGAL - Registro no existe
```

**Soluciones**:

- Verificar que los registros 0, 1, 2 estén configurados en el simulador
- Verificar que sean tipo "Holding Registers"

## Próximos Pasos

Una vez que la comunicación funcione correctamente:

1. Probar con los registros reales del ME631 (ver manual)
2. Integrar el código Modbus al `main.cpp`
3. Reemplazar las funciones de simulación con lecturas Modbus reales
4. Ajustar el intervalo de lectura según necesidades

## Referencias

- [Librería Modbus-ESP8266](https://github.com/emelianov/modbus-esp8266)
- [Manual ME631](../ME631-Modbus-RTU-Communication-Protocol-V3-4-181101-En.pdf)
