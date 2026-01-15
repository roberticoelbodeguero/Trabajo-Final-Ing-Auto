/*
  Código para TTGO T-Beam con GPS NEO-6M/8M
  CON FECHA Y HORA LOCAL CORRECTA + BLUETOOTH
*/

#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <BluetoothSerial.h>

// Configuración para TTGO T-Beam
#define SERIAL_BAUD 115200

// Pines del GPS para TTGO T-Beam
#define GPS_RX_PIN 34    // ESP32 RX pin (conectado a TX del GPS)
#define GPS_TX_PIN 12    // ESP32 TX pin (conectado a RX del GPS)
#define GPS_BAUD 9600    // Baud rate del módulo GPS NEO-6M/8M

// LED integrado en TTGO T-Beam
#define LED_PIN 14       // LED azul en T-Beam v1.0

// Configuración de Zona Horaria 
#define TIME_ZONE_OFFSET -5  
#define DAYLIGHT_SAVING true  // true si tu zona tiene horario de verano

// Configuración Bluetooth
#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error Bluetooth no está habilitado! Ve a: Herramientas -> Opciones de compilación -> Bluetooth -> Enabled
#endif

// Objetos para GPS y Bluetooth
HardwareSerial gpsSerial(1);  // Usar UART1 para GPS
TinyGPSPlus gps;
BluetoothSerial SerialBT;

// Variables para control
bool gpsTimeValid = false;
int lastSecond = -1;
int lastDay = -1;

// Variables para control de envío Bluetooth
bool bluetoothConnected = false;
unsigned long lastBluetoothSend = 0;
const unsigned long bluetoothInterval = 1000; // Enviar cada segundo
bool bluetoothEnabled = true; // Cambia a false para desactivar Bluetooth

// Variables para estadísticas
unsigned long lastSatelliteCheck = 0;
const unsigned long satelliteCheckInterval = 5000; // Verificar satélites cada 5 segundos
int lastSatelliteCount = 0;

// Estructura para datos GPS
struct GPSData {
  float latitude;
  float longitude;
  float altitude;
  float speed;
  int satellites;
  float hdop;
  String date;
  String timeUTC;
  String timeLocal;
  int year;
  int month;
  int day;
  int hour;
  int minute;
  int second;
  bool valid;
};

void setup() { 
  // Iniciar Serial Monitor
  delay(1000);
  Serial.begin(SERIAL_BAUD);
  Serial.println("╔══════════════════════════════════════╗");
  Serial.println("║ TTGO T-Beam GPS - Fecha/Hora Local   ║");
  Serial.println("║        + Bluetooth ESP32             ║");
  Serial.println("╚══════════════════════════════════════╝");
  
  Serial.println("\n📍 Coloca el dispositivo al aire libre");
  Serial.println("⏱️  Esperando señal GPS para tiempo preciso");

  // Configurar LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Inicializar comunicación con GPS
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  
  // Inicializar Bluetooth si está habilitado
  if (bluetoothEnabled) {
    initBluetooth();
  }
  
  // Parpadeo inicial del LED
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(200);
    digitalWrite(LED_PIN, LOW);
    delay(200);
  }
  
  Serial.println("\n✅ Sistema inicializado");
  Serial.println("══════════════════════════════════════");
  
  // Mostrar estado inicial
  Serial.println("📡 Iniciando recepción GPS...");
  Serial.println("──────────────────────────────────────");
}

void initBluetooth() {
  // Inicializar Bluetooth con nombre del dispositivo
  String deviceName = "TTGO-TBeam-GPS-" + String(ESP.getEfuseMac(), HEX);
  SerialBT.begin(deviceName.c_str());
  
  Serial.println("\n══════════════════════════════════════");
  Serial.println("🔵 BLUETOOTH INICIALIZADO");
  Serial.print("📱 Nombre del dispositivo: ");
  Serial.println(deviceName);
  Serial.println("📲 Conecta desde tu app Bluetooth");
  Serial.println("   o Terminal Bluetooth Serial");
  Serial.println("══════════════════════════════════════");
}

void loop() {
  // Leer datos del GPS continuamente
  readGPSData();
  
  // Gestionar conexiones Bluetooth
  if (bluetoothEnabled) {
    checkBluetoothConnection();
  }
  
  // Mostrar información en monitor serie
  static unsigned long lastDisplay = 0;
  if (millis() - lastDisplay >= 1000) {
    lastDisplay = millis();
    
    if (gps.location.isValid() && gpsTimeValid) {
      digitalWrite(LED_PIN, HIGH);
      
      // Solo mostrar cuando cambie el segundo para evitar spam
      if (gps.time.second() != lastSecond || gps.date.day() != lastDay) {
        lastSecond = gps.time.second();
        lastDay = gps.date.day();
        
        // Mostrar en monitor serie
        displayGPSInfoWithLocalTime();
        
        // Enviar datos por Bluetooth si está conectado
        if (bluetoothEnabled && bluetoothConnected) {
          sendDataToBluetooth();
        }
      }
    } else {
      // LED parpadeando cuando busca señal
      static bool ledState = false;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
      
      // Mostrar estado de búsqueda cada 10 segundos
      static unsigned long lastStatus = 0;
      if (millis() - lastStatus >= 10000) {
        lastStatus = millis();
        displaySearchingStatus();
      }
    }
  }
  
  // Verificar satélites periódicamente
  if (millis() - lastSatelliteCheck >= satelliteCheckInterval) {
    lastSatelliteCheck = millis();
    checkSatelliteStatus();
  }
  
  // Leer comandos desde Bluetooth
  if (bluetoothEnabled && SerialBT.available()) {
    handleBluetoothCommands();
  }
}

void readGPSData() {
  while (gpsSerial.available() > 0) {
    char c = gpsSerial.read();
    gps.encode(c);
    
    // Verificar si recibimos datos de tiempo
    if (gps.time.isUpdated() || gps.date.isUpdated()) {
      gpsTimeValid = true;
    }
    
    // Mostrar datos NMEA crudos en monitor serie (opcional, para debug)
    // Serial.write(c); // Descomentar para ver datos NMEA crudos
  }
}

void checkBluetoothConnection() {
  static bool wasConnected = false;
  
  if (SerialBT.hasClient()) {
    if (!wasConnected) {
      bluetoothConnected = true;
      wasConnected = true;
      Serial.println("\n✅ Dispositivo Bluetooth conectado");
      digitalWrite(LED_PIN, HIGH);
      delay(500);
      digitalWrite(LED_PIN, LOW);
      delay(500);
      digitalWrite(LED_PIN, HIGH);
      
      // Enviar mensaje de bienvenida
      SerialBT.println("\n🔵 TTGO T-Beam GPS Connected");
      SerialBT.println("📍 GPS Data Stream Started");
      SerialBT.println("────────────────────");
    }
  } else {
    if (wasConnected) {
      bluetoothConnected = false;
      wasConnected = false;
      Serial.println("\n❌ Bluetooth desconectado");
      digitalWrite(LED_PIN, LOW);
    }
  }
}

void checkSatelliteStatus() {
  int currentSatellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
  
  if (currentSatellites != lastSatelliteCount) {
    lastSatelliteCount = currentSatellites;
    
    Serial.print("\n📡 Satélites detectados: ");
    Serial.println(currentSatellites);
    
    if (currentSatellites >= 4) {
      Serial.println("✅ Señal suficiente para posicionamiento");
    } else if (currentSatellites > 0) {
      Serial.println("⚠️  Señal insuficiente, necesita al menos 4 satélites");
    } else {
      Serial.println("❌ Sin satélites detectados");
    }
    
    // Enviar por Bluetooth si está conectado
    if (bluetoothEnabled && bluetoothConnected) {
      SerialBT.print("📡 Satélites: ");
      SerialBT.println(currentSatellites);
      if (currentSatellites >= 4) {
        SerialBT.println("✅ Señal OK");
      }
      SerialBT.println("────────────────────");
    }
  }
}

GPSData getGPSData() {
  GPSData data;
  
  // Coordenadas
  data.latitude = gps.location.isValid() ? gps.location.lat() : 0.0;
  data.longitude = gps.location.isValid() ? gps.location.lng() : 0.0;
  data.altitude = gps.altitude.isValid() ? gps.altitude.meters() : 0.0;
  data.speed = gps.speed.isValid() ? gps.speed.kmph() : 0.0;
  data.satellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
  data.hdop = gps.hdop.isValid() ? gps.hdop.hdop() : 99.9;
  data.valid = gps.location.isValid();
  
  // Tiempo UTC
  if (gps.date.isValid() && gps.time.isValid()) {
    data.year = gps.date.year();
    data.month = gps.date.month();
    data.day = gps.date.day();
    data.hour = gps.time.hour();
    data.minute = gps.time.minute();
    data.second = gps.time.second();
    
    data.date = String(data.year) + "-" + 
                formatTwoDigits(data.month) + "-" + 
                formatTwoDigits(data.day);
    
    data.timeUTC = formatTwoDigits(data.hour) + ":" + 
                   formatTwoDigits(data.minute) + ":" + 
                   formatTwoDigits(data.second);
    
    // Calcular hora local
    int localHour = data.hour + TIME_ZONE_OFFSET;
    if (DAYLIGHT_SAVING && isDaylightSavingTime(data.month, data.day, data.year)) {
      localHour += 1;
    }
    if (localHour >= 24) localHour -= 24;
    if (localHour < 0) localHour += 24;
    
    data.timeLocal = formatTwoDigits(localHour) + ":" + 
                     formatTwoDigits(data.minute) + ":" + 
                     formatTwoDigits(data.second);
  } else {
    data.date = "0000-00-00";
    data.timeUTC = "00:00:00";
    data.timeLocal = "00:00:00";
    data.year = 0;
    data.month = 0;
    data.day = 0;
    data.hour = 0;
    data.minute = 0;
    data.second = 0;
  }
  
  return data;
}

void sendDataToBluetooth() {
  if (millis() - lastBluetoothSend >= bluetoothInterval) {
    lastBluetoothSend = millis();
    
    GPSData data = getGPSData();
    
    // Solo enviar datos válidos por Bluetooth
    if (data.valid) {
      // Formato JSON para apps
      SerialBT.println("{");
      SerialBT.print("\"valid\": "); SerialBT.print(data.valid ? "true" : "false"); SerialBT.println(",");
      SerialBT.print("\"latitude\": "); SerialBT.print(data.latitude, 8); SerialBT.println(",");
      SerialBT.print("\"longitude\": "); SerialBT.print(data.longitude, 8); SerialBT.println(",");
      SerialBT.print("\"altitude\": "); SerialBT.print(data.altitude, 2); SerialBT.println(",");
      SerialBT.print("\"speed\": "); SerialBT.print(data.speed, 2); SerialBT.println(",");
      SerialBT.print("\"satellites\": "); SerialBT.print(data.satellites); SerialBT.println(",");
      SerialBT.print("\"hdop\": "); SerialBT.print(data.hdop, 1); SerialBT.println(",");
      SerialBT.print("\"date\": \""); SerialBT.print(data.date); SerialBT.println("\",");
      SerialBT.print("\"time_utc\": \""); SerialBT.print(data.timeUTC); SerialBT.println("\",");
      SerialBT.print("\"time_local\": \""); SerialBT.print(data.timeLocal); SerialBT.println("\",");
      SerialBT.print("\"timestamp\": "); SerialBT.print(millis() / 1000);
      SerialBT.println("\n}");
      
      // Formato legible simple
      SerialBT.print("📍 Lat: "); SerialBT.print(data.latitude, 6);
      SerialBT.print(" Lon: "); SerialBT.println(data.longitude, 6);
      SerialBT.print("📅 "); SerialBT.print(data.date);
      SerialBT.print(" 🕐 "); SerialBT.println(data.timeLocal);
      SerialBT.print("📡 Sat: "); SerialBT.print(data.satellites);
      SerialBT.print(" 🎯 HDOP: "); SerialBT.println(data.hdop, 1);
      SerialBT.println("────────────────────");
    } else {
      // Datos no válidos
      SerialBT.println("{\"valid\": false, \"status\": \"No GPS signal\"}");
      SerialBT.println("⚠️  Esperando señal GPS...");
      SerialBT.print("📡 Satélites: "); SerialBT.println(data.satellites);
      SerialBT.println("────────────────────");
    }
  }
}

void handleBluetoothCommands() {
  String command = SerialBT.readStringUntil('\n');
  command.trim();
  
  Serial.print("Comando BT recibido: ");
  Serial.println(command);
  
  if (command == "HELP" || command == "?") {
    sendBluetoothHelp();
  } 
  else if (command == "STATUS") {
    sendBluetoothStatus();
  }
  else if (command == "DATA") {
    sendDataToBluetooth();
  }
  else if (command == "RAW") {
    sendRawGPSData();
  }
  else if (command == "MAP") {
    sendGoogleMapsLink();
  }
  else if (command == "LED ON") {
    digitalWrite(LED_PIN, HIGH);
    SerialBT.println("LED encendido");
  }
  else if (command == "LED OFF") {
    digitalWrite(LED_PIN, LOW);
    SerialBT.println("LED apagado");
  }
  else if (command == "BLINK") {
    blinkLED();
  }
  else if (command == "SATELLITES") {
    sendSatelliteInfo();
  }
  else {
    SerialBT.print("Comando desconocido: ");
    SerialBT.println(command);
    SerialBT.println("Escribe HELP para ver comandos disponibles");
  }
}

void sendRawGPSData() {
  GPSData data = getGPSData();
  
  SerialBT.println("=== DATOS GPS DETALLADOS ===");
  SerialBT.print("📍 Posición: ");
  if (data.valid) {
    SerialBT.print("VÁLIDA");
  } else {
    SerialBT.print("NO VÁLIDA");
  }
  SerialBT.println();
  
  SerialBT.print("Latitud:  "); SerialBT.println(data.latitude, 8);
  SerialBT.print("Longitud: "); SerialBT.println(data.longitude, 8);
  SerialBT.print("Altitud:  "); SerialBT.print(data.altitude, 1); SerialBT.println(" m");
  SerialBT.print("Velocidad: "); SerialBT.print(data.speed, 1); SerialBT.println(" km/h");
  SerialBT.print("Satélites: "); SerialBT.println(data.satellites);
  SerialBT.print("Precisión: HDOP="); SerialBT.println(data.hdop, 1);
  SerialBT.print("Fecha UTC: "); SerialBT.println(data.date);
  SerialBT.print("Hora UTC:  "); SerialBT.println(data.timeUTC);
  SerialBT.print("Hora Local: "); SerialBT.println(data.timeLocal);
  SerialBT.println("===========================");
}

void sendGoogleMapsLink() {
  GPSData data = getGPSData();
  if (data.valid) {
    SerialBT.print("https://maps.google.com/?q=");
    SerialBT.print(data.latitude, 6);
    SerialBT.print(",");
    SerialBT.println(data.longitude, 6);
  } else {
    SerialBT.println("❌ No hay coordenadas válidas para mapa");
  }
}

void blinkLED() {
  SerialBT.println("💡 Parpadeando LED...");
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(200);
    digitalWrite(LED_PIN, LOW);
    delay(200);
  }
  SerialBT.println("✅ Listo");
}

void sendSatelliteInfo() {
  int satellites = gps.satellites.isValid() ? gps.satellites.value() : 0;
  
  SerialBT.println("=== INFO SATÉLITES ===");
  SerialBT.print("Total: ");
  SerialBT.println(satellites);
  
  if (satellites >= 4) {
    SerialBT.println("✅ Señal suficiente para GPS");
  } else if (satellites > 0) {
    SerialBT.println("⚠️  Señal insuficiente");
    SerialBT.print("Necesita: ");
    SerialBT.print(4 - satellites);
    SerialBT.println(" satélites más");
  } else {
    SerialBT.println("❌ Sin señal");
    SerialBT.println("Coloca al aire libre");
  }
  
  if (gps.hdop.isValid()) {
    SerialBT.print("Precisión (HDOP): ");
    SerialBT.println(gps.hdop.hdop(), 1);
    if (gps.hdop.hdop() < 1.0) {
      SerialBT.println("🎯 Excelente precisión");
    } else if (gps.hdop.hdop() < 2.0) {
      SerialBT.println("✅ Buena precisión");
    } else if (gps.hdop.hdop() < 5.0) {
      SerialBT.println("⚠️  Precisión moderada");
    } else {
      SerialBT.println("❌ Baja precisión");
    }
  }
  SerialBT.println("=====================");
}

void sendBluetoothHelp() {
  SerialBT.println("\n=== COMANDOS DISPONIBLES ===");
  SerialBT.println("HELP        - Esta ayuda");
  SerialBT.println("STATUS      - Estado del sistema");
  SerialBT.println("DATA        - Enviar datos GPS (JSON)");
  SerialBT.println("RAW         - Datos GPS detallados");
  SerialBT.println("SATELLITES  - Info de satélites");
  SerialBT.println("MAP         - Enlace Google Maps");
  SerialBT.println("LED ON/OFF  - Controlar LED");
  SerialBT.println("BLINK       - Parpadear LED");
  SerialBT.println("===========================\n");
}

void sendBluetoothStatus() {
  SerialBT.println("\n=== ESTADO DEL SISTEMA ===");
  SerialBT.print("GPS válido: ");
  SerialBT.println(gps.location.isValid() ? "✅ SÍ" : "❌ NO");
  
  SerialBT.print("Satélites: ");
  SerialBT.println(gps.satellites.isValid() ? String(gps.satellites.value()) : "0");
  
  SerialBT.print("Tiempo válido: ");
  SerialBT.println(gps.time.isValid() ? "✅ SÍ" : "❌ NO");
  
  SerialBT.print("Uptime: ");
  SerialBT.print(millis() / 1000);
  SerialBT.println(" segundos");
  
  SerialBT.print("Memoria libre: ");
  SerialBT.print(ESP.getFreeHeap() / 1024);
  SerialBT.println(" KB");
  
  SerialBT.print("Bluetooth: ");
  SerialBT.println(bluetoothConnected ? "✅ CONECTADO" : "❌ DESCONECTADO");
  
  SerialBT.println("==========================\n");
}

// Funciones originales para mostrar en monitor serie
void displayGPSInfoWithLocalTime() {
  Serial.println("\n┌──────────────────────────────────────┐");
  Serial.println("│        📍 SEÑAL GPS OBTENIDA         │");
  Serial.println("├──────────────────────────────────────┤");
  
  // --- COORDENADAS PRECISAS ---
  Serial.print("│ Latitud:  ");
  Serial.print(gps.location.lat(), 8);
  Serial.println(" │");
  
  Serial.print("│ Longitud: ");
  Serial.print(gps.location.lng(), 8);
  Serial.println(" │");
  
  Serial.println("├──────────────────────────────────────┤");
  
  // --- FECHA Y HORA CORRECTAS ---
  if (gps.date.isValid() && gps.time.isValid()) {
    // Obtener hora UTC del GPS
    int utcHour = gps.time.hour();
    int utcMinute = gps.time.minute();
    int utcSecond = gps.time.second();
    
    int day = gps.date.day();
    int month = gps.date.month();
    int year = gps.date.year();
    
    // Convertir a hora local
    int localHour = utcHour + TIME_ZONE_OFFSET;
    
    // Ajustar por horario de verano si es necesario
    if (DAYLIGHT_SAVING && isDaylightSavingTime(month, day, year)) {
      localHour += 1; // Horario de verano
    }
    
    // Ajustar si pasa de 24 horas o es negativo
    if (localHour >= 24) {
      localHour -= 24;
    } else if (localHour < 0) {
      localHour += 24;
    }
    
    // Mostrar fecha local
    Serial.print("│ Fecha:    ");
    Serial.print(formatTwoDigits(day));
    Serial.print("/");
    Serial.print(formatTwoDigits(month));
    Serial.print("/");
    Serial.print(year);
    Serial.println("              │");
    
    // Mostrar hora local
    Serial.print("│ Hora Local: ");
    Serial.print(formatTwoDigits(localHour));
    Serial.print(":");
    Serial.print(formatTwoDigits(utcMinute));
    Serial.print(":");
    Serial.print(formatTwoDigits(utcSecond));
    Serial.println("           │");
    
    // Mostrar hora UTC también
    Serial.print("│ Hora UTC:   ");
    Serial.print(formatTwoDigits(utcHour));
    Serial.print(":");
    Serial.print(formatTwoDigits(utcMinute));
    Serial.print(":");
    Serial.print(formatTwoDigits(utcSecond));
    Serial.println("           │");
  } else {
    Serial.println("│ Fecha/Hora: No disponible          │");
  }
  
  Serial.println("├──────────────────────────────────────┤");
  
  // --- INFORMACIÓN ADICIONAL ---
  if (gps.altitude.isValid()) {
    Serial.print("│ Altitud:  ");
    Serial.print(gps.altitude.meters(), 1);
    Serial.println(" metros           │");
  } else {
    Serial.println("│ Altitud:  No disponible           │");
  }
  
  if (gps.speed.isValid()) {
    Serial.print("│ Velocidad: ");
    Serial.print(gps.speed.kmph(), 1);
    Serial.println(" km/h             │");
  } else {
    Serial.println("│ Velocidad: 0.0 km/h              │");
  }
  
  if (gps.satellites.isValid()) {
    Serial.print("│ Satélites: ");
    Serial.print(gps.satellites.value());
    Serial.println("                   │");
  } else {
    Serial.println("│ Satélites: No disponible         │");
  }
  
  if (gps.hdop.isValid()) {
    Serial.print("│ Precisión: HDOP=");
    Serial.print(gps.hdop.hdop(), 1);
    Serial.println("             │");
  }
  
  Serial.println("├──────────────────────────────────────┤");
  
  // --- ENLACE GOOGLE MAPS ---
  Serial.print("│ maps.google.com/?q=");
  Serial.print(gps.location.lat(), 6);
  Serial.print(",");
  Serial.print(gps.location.lng(), 6);
  Serial.println(" │");
  
  Serial.println("└──────────────────────────────────────┘");
}

// Función para determinar horario de verano (simplificada para Europa)
bool isDaylightSavingTime(int month, int day, int year) {
  // Reglas simplificadas para Europa:
  // Horario de verano: último domingo de marzo (02:00) a último domingo de octubre (03:00)
  
  if (month > 3 && month < 10) {
    return true; // Abril a Septiembre: horario de verano
  } else if (month == 3 && day >= 25) {
    return true; // Finales de marzo
  } else if (month == 10 && day <= 25) {
    return true; // Inicios de octubre
  }
  return false;
}

// Función para formatear números con 2 dígitos
String formatTwoDigits(int number) {
  if (number < 10) {
    return "0" + String(number);
  }
  return String(number);
}

void displaySearchingStatus() {
  Serial.println("\n┌──────────────────────────────────────┐");
  Serial.println("│        🔍 BUSCANDO SEÑAL GPS         │");
  Serial.println("├──────────────────────────────────────┤");
  
  // Verificar recepción de datos
  bool receivingData = false;
  unsigned long startCheck = millis();
  while (millis() - startCheck < 200) {
    if (gpsSerial.available()) {
      receivingData = true;
      break;
    }
  }
  
  if (receivingData) {
    Serial.println("│ ✅ Recibiendo datos NMEA           │");
    
    // Verificar si tenemos algún dato de tiempo aunque no haya posición
    if (gps.time.isValid() || gps.date.isValid()) {
      Serial.print("│ ⏱️  Tiempo GPS: ");
      if (gps.time.isValid()) {
        Serial.print(formatTwoDigits(gps.time.hour()));
        Serial.print(":");
        Serial.print(formatTwoDigits(gps.time.minute()));
        Serial.print(":");
        Serial.print(formatTwoDigits(gps.time.second()));
      } else {
        Serial.print("--:--:--");
      }
      Serial.println(" UTC    │");
    } else {
      Serial.println("│ ⏱️  Esperando tiempo GPS...        │");
    }
  } else {
    Serial.println("│ ❌ Sin datos del GPS              │");
    Serial.println("│   Verifica conexiones:            │");
    Serial.println("│   - Pines RX=34, TX=12            │");
    Serial.println("│   - Antena GPS conectada          │");
  }
  
  // Mostrar satélites
  if (gps.satellites.isValid()) {
    Serial.print("│ 📡 Satélites: ");
    Serial.print(gps.satellites.value());
    if (gps.satellites.value() >= 4) {
      Serial.println(" (Suficientes) │");
    } else {
      Serial.print(" (Necesita ");
      Serial.print(4 - gps.satellites.value());
      Serial.println(" más) │");
    }
  } else {
    Serial.println("│ 📡 Satélites: 0                 │");
  }
  
  Serial.println("│                                    │");
  Serial.println("│ 📍 Coloca al AIRE LIBRE            │");
  Serial.println("│ ⏳ Puede tardar varios minutos      │");
  Serial.println("└──────────────────────────────────────┘");
}
