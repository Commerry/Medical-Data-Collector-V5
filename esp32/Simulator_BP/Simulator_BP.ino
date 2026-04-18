/**
 * ========================================
 *  ESP32 Blood Pressure Monitor Simulator
 * ========================================
 * 
 * จำลองเครื่องวัดความดัน (BP Monitor) แบบ RS232
 * ส่งข้อมูล JSON ในรูปแบบเดียวกับเครื่องจริง
 * 
 * Hardware:
 *   - ESP32 (Simulator)
 *   - เชื่อมต่อกับ ESP32 RS232 Reader
 * 
 * Connections:
 *   ESP32 Simulator TX (GPIO17) → ESP32 Reader RX (GPIO16)
 *   ESP32 Simulator GND → ESP32 Reader GND
 * 
 * Data Format (เหมือนเครื่องจริง):
 * {
 *   "idcard": "1900101183755",
 *   "blood_pressure_h": 120,
 *   "blood_pressure_l": 80,
 *   "heart_rate": 75
 * }
 * 
 * โหมดการทำงาน:
 *   1. Auto Mode: ส่งข้อมูลอัตโนมัติทุก 8 วินาที
 *   2. Button Mode: กดปุ่ม GPIO0 (BOOT) เพื่อส่งข้อมูล
 *   3. Serial Command: พิมพ์ "send" หรือ "bp:120/80 pulse:75 id:1234567890123"
 */

#include <ArduinoJson.h>

// ===== Pin Configuration =====
#define TX_PIN 17          // ต่อกับ ESP32 Reader RX (GPIO16)
#define LED_PIN 2          // Built-in LED
#define BUTTON_PIN 0       // BOOT button (GPIO0)

// ===== Serial Configuration =====
#define RS232_BAUD 115200  // Baud rate สำหรับ BP Monitor

// ===== Mode Configuration =====
#define AUTO_SEND_ENABLED true    // true = ส่งอัตโนมัติ, false = กดปุ่มเท่านั้น
#define AUTO_SEND_INTERVAL 8000   // ส่งทุก 8 วินาที (ในโหมด Auto)

// ===== Data Ranges (สำหรับสุ่มค่า) =====
#define BP_SYS_MIN 90      // ความดันบนต่ำสุด (mmHg)
#define BP_SYS_MAX 180     // ความดันบนสูงสุด (mmHg)
#define BP_DIA_MIN 60      // ความดันล่างต่ำสุด (mmHg)
#define BP_DIA_MAX 110     // ความดันล่างสูงสุด (mmHg)
#define PULSE_MIN 50       // ชีพจรต่ำสุด (bpm)
#define PULSE_MAX 120      // ชีพจรสูงสุด (bpm)

// ===== ID Card List (สำหรับทดสอบ) =====
String idCardList[] = {
  "1900101183755",  // ตัวอย่าง ID Card 1
  "1234567890123",  // ตัวอย่าง ID Card 2
  "9876543210987",  // ตัวอย่าง ID Card 3
  "1111111111111",  // ตัวอย่าง ID Card 4
  "2222222222222"   // ตัวอย่าง ID Card 5
};
int idCardCount = 5;
int currentIdIndex = 0;

// ===== Variables =====
unsigned long lastSendTime = 0;
unsigned long lastButtonPress = 0;
bool lastButtonState = HIGH;
int sendCount = 0;

// Custom values (from serial command)
bool useCustomValues = false;
int customBpSys = 0;
int customBpDia = 0;
int customPulse = 0;
String customIdCard = "";

// ===== Functions =====
void sendBPData() {
  int bpSys, bpDia, pulse;
  String idCard;
  
  // ถ้ามีค่า custom ให้ใช้ค่า custom
  if (useCustomValues) {
    bpSys = customBpSys;
    bpDia = customBpDia;
    pulse = customPulse;
    idCard = customIdCard;
    useCustomValues = false;  // ใช้ครั้งเดียวแล้วกลับไปสุ่ม
  } else {
    // สุ่มค่า
    bpSys = random(BP_SYS_MIN, BP_SYS_MAX + 1);
    bpDia = random(BP_DIA_MIN, BP_DIA_MAX + 1);
    pulse = random(PULSE_MIN, PULSE_MAX + 1);
    
    // เลือก ID Card จาก list (สลับไปเรื่อยๆ)
    idCard = idCardList[currentIdIndex];
    currentIdIndex = (currentIdIndex + 1) % idCardCount;
  }
  
  sendCount++;
  
  Serial.println("\n========================================");
  Serial.printf("📤 Sending BP Data #%d\n", sendCount);
  Serial.println("========================================");
  
  // สร้าง JSON (เหมือนเครื่องจริง)
  StaticJsonDocument<512> doc;
  doc["idcard"] = idCard;
  doc["blood_pressure_h"] = bpSys;
  doc["blood_pressure_l"] = bpDia;
  doc["heart_rate"] = pulse;
  
  // แสดงข้อมูล
  Serial.printf("💳 ID Card: %s\n", idCard.c_str());
  Serial.printf("💉 BP: %d/%d mmHg\n", bpSys, bpDia);
  Serial.printf("💓 Pulse: %d bpm\n", pulse);
  
  // ประเมินความดัน
  String category = "";
  if (bpSys < 120 && bpDia < 80) category = "✅ ปกติ (Normal)";
  else if (bpSys < 130 && bpDia < 80) category = "⚠️  สูงกว่าปกติเล็กน้อย (Elevated)";
  else if (bpSys < 140 || bpDia < 90) category = "🟡 ระยะที่ 1 (Stage 1)";
  else if (bpSys < 180 || bpDia < 120) category = "🟠 ระยะที่ 2 (Stage 2)";
  else category = "🔴 อันตราย (Crisis)";
  
  Serial.printf("📊 Category: %s\n", category.c_str());
  
  // Serialize JSON
  String jsonStr;
  serializeJson(doc, jsonStr);
  
  Serial.println("\n📡 JSON Sent:");
  serializeJsonPretty(doc, Serial);
  Serial.println();
  
  Serial.printf("📏 Size: %d bytes\n", jsonStr.length());
  Serial.println("========================================\n");
  
  // ส่งผ่าน Serial2 (Hardware)
  Serial2.println(jsonStr);
  
  // กระพริบ LED
  digitalWrite(LED_PIN, HIGH);
  delay(100);
  digitalWrite(LED_PIN, LOW);
}

void parseCommand(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  
  // Command: bp:120/80 pulse:75 id:1234567890123
  if (cmd.indexOf("bp:") >= 0) {
    int bpIdx = cmd.indexOf("bp:");
    int slashIdx = cmd.indexOf("/", bpIdx);
    int spaceIdx = cmd.indexOf(" ", slashIdx);
    
    if (spaceIdx < 0) spaceIdx = cmd.length();
    
    if (slashIdx > bpIdx) {
      String sysStr = cmd.substring(bpIdx + 3, slashIdx);
      String diaStr = cmd.substring(slashIdx + 1, spaceIdx);
      
      customBpSys = sysStr.toInt();
      customBpDia = diaStr.toInt();
      
      Serial.printf("✅ BP set: %d/%d\n", customBpSys, customBpDia);
      useCustomValues = true;
    }
  }
  
  // Command: pulse:75
  if (cmd.indexOf("pulse:") >= 0) {
    int pulseIdx = cmd.indexOf("pulse:");
    int spaceIdx = cmd.indexOf(" ", pulseIdx);
    if (spaceIdx < 0) spaceIdx = cmd.length();
    
    String pulseStr = cmd.substring(pulseIdx + 6, spaceIdx);
    customPulse = pulseStr.toInt();
    
    Serial.printf("✅ Pulse set: %d bpm\n", customPulse);
    useCustomValues = true;
  }
  
  // Command: id:1234567890123
  if (cmd.indexOf("id:") >= 0) {
    int idIdx = cmd.indexOf("id:");
    int spaceIdx = cmd.indexOf(" ", idIdx);
    if (spaceIdx < 0) spaceIdx = cmd.length();
    
    customIdCard = cmd.substring(idIdx + 3, spaceIdx);
    customIdCard.trim();
    
    Serial.printf("✅ ID Card set: %s\n", customIdCard.c_str());
    useCustomValues = true;
  }
  
  // ถ้าตั้งค่า custom แล้ว ให้ส่งทันที
  if (useCustomValues) {
    // ถ้าไม่ได้ระบุบางค่า ให้สุ่ม
    if (customBpSys == 0) customBpSys = random(BP_SYS_MIN, BP_SYS_MAX + 1);
    if (customBpDia == 0) customBpDia = random(BP_DIA_MIN, BP_DIA_MAX + 1);
    if (customPulse == 0) customPulse = random(PULSE_MIN, PULSE_MAX + 1);
    if (customIdCard == "") customIdCard = idCardList[0];
    
    Serial.println("\n💬 Sending custom data...");
    sendBPData();
    lastSendTime = millis();
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  
  Serial.println("\n\n");
  Serial.println("===========================================");
  Serial.println("  ESP32 Blood Pressure Monitor Simulator  ");
  Serial.println("===========================================");
  
  // Setup Serial2 (Hardware UART2)
  Serial2.begin(RS232_BAUD, SERIAL_8N1, -1, TX_PIN);
  Serial.printf("✅ Serial2 TX: GPIO%d @ %d baud\n", TX_PIN, RS232_BAUD);
  
  // Setup LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  Serial.printf("✅ LED: GPIO%d\n", LED_PIN);
  
  // Setup Button
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.printf("✅ Button: GPIO%d (BOOT Button)\n", BUTTON_PIN);
  
  Serial.println("\n📋 Configuration:");
  Serial.printf("   • Auto Send: %s\n", AUTO_SEND_ENABLED ? "ENABLED" : "DISABLED");
  if (AUTO_SEND_ENABLED) {
    Serial.printf("   • Interval: %d ms (%.1f sec)\n", AUTO_SEND_INTERVAL, AUTO_SEND_INTERVAL/1000.0);
  }
  Serial.printf("   • BP Systolic: %d - %d mmHg\n", BP_SYS_MIN, BP_SYS_MAX);
  Serial.printf("   • BP Diastolic: %d - %d mmHg\n", BP_DIA_MIN, BP_DIA_MAX);
  Serial.printf("   • Pulse: %d - %d bpm\n", PULSE_MIN, PULSE_MAX);
  Serial.printf("   • ID Cards: %d cards in rotation\n", idCardCount);
  
  Serial.println("\n📡 Data Format (JSON - เหมือนเครื่องจริง):");
  Serial.println(R"({
  "idcard": "1900101183755",
  "blood_pressure_h": 120,
  "blood_pressure_l": 80,
  "heart_rate": 75
})");
  
  Serial.println("\n🎮 Controls:");
  Serial.println("   • Press BOOT button to send data");
  Serial.println("   • Type 'send' in Serial Monitor");
  Serial.println("   • Type 'bp:120/80 pulse:75 id:1234567890123'");
  if (AUTO_SEND_ENABLED) {
    Serial.printf("   • Auto send every %.1f seconds\n", AUTO_SEND_INTERVAL/1000.0);
  }
  
  Serial.println("\n💡 Examples:");
  Serial.println("   send                    - ส่งข้อมูลทันที");
  Serial.println("   bp:140/90               - ส่ง BP 140/90");
  Serial.println("   bp:120/80 pulse:65      - ส่ง BP + Pulse");
  Serial.println("   id:1900101183755        - เปลี่ยน ID Card");
  Serial.println("   bp:130/85 pulse:72 id:1234567890123  - ครบทั้งหมด");
  
  Serial.println("\n🔌 Wiring:");
  Serial.printf("   ESP32 TX (GPIO%d) → ESP32 Reader RX (GPIO16)\n", TX_PIN);
  Serial.println("   ESP32 GND → ESP32 Reader GND");
  
  Serial.println("\n===========================================");
  Serial.println("✅ Simulator Ready!");
  Serial.println("===========================================\n");
  
  // กระพริบ LED 3 ครั้ง
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(100);
    digitalWrite(LED_PIN, LOW);
    delay(100);
  }
  
  randomSeed(analogRead(0));
  lastSendTime = millis();
  
  Serial.println("📝 ID Cards in rotation:");
  for (int i = 0; i < idCardCount; i++) {
    Serial.printf("   %d. %s\n", i+1, idCardList[i].c_str());
  }
  Serial.println();
}

void loop() {
  unsigned long currentTime = millis();
  
  // ===== Auto Send Mode =====
  if (AUTO_SEND_ENABLED && (currentTime - lastSendTime >= AUTO_SEND_INTERVAL)) {
    sendBPData();
    lastSendTime = currentTime;
  }
  
  // ===== Button Mode =====
  bool buttonState = digitalRead(BUTTON_PIN);
  if (buttonState == LOW && lastButtonState == HIGH) {
    // Debounce
    if (currentTime - lastButtonPress > 300) {
      Serial.println("\n🔘 Button Pressed!");
      sendBPData();
      lastButtonPress = currentTime;
      lastSendTime = currentTime;  // Reset auto send timer
    }
  }
  lastButtonState = buttonState;
  
  // ===== Serial Command Mode =====
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    
    if (cmd.length() == 0) return;
    
    String cmdLower = cmd;
    cmdLower.toLowerCase();
    
    if (cmdLower == "send" || cmdLower == "s") {
      Serial.println("\n💬 Command: SEND");
      sendBPData();
      lastSendTime = currentTime;
    }
    else if (cmdLower == "help" || cmdLower == "h" || cmdLower == "?") {
      Serial.println("\n📖 Commands:");
      Serial.println("   send / s  - Send BP data");
      Serial.println("   help / h  - Show this help");
      Serial.println("   info / i  - Show configuration");
      Serial.println("   list / l  - List ID cards");
      Serial.println("\n   Custom Data:");
      Serial.println("   bp:120/80               - Set BP");
      Serial.println("   pulse:75                - Set Pulse");
      Serial.println("   id:1234567890123        - Set ID Card");
      Serial.println("   bp:130/85 pulse:72 id:1900101183755  - All together");
    }
    else if (cmdLower == "info" || cmdLower == "i") {
      Serial.println("\n📊 Current Configuration:");
      Serial.printf("   • Auto Send: %s\n", AUTO_SEND_ENABLED ? "ENABLED" : "DISABLED");
      Serial.printf("   • Interval: %.1f sec\n", AUTO_SEND_INTERVAL/1000.0);
      Serial.printf("   • Send Count: %d\n", sendCount);
      Serial.printf("   • TX Pin: GPIO%d\n", TX_PIN);
      Serial.printf("   • Baud Rate: %d\n", RS232_BAUD);
      Serial.printf("   • Current ID Index: %d/%d\n", currentIdIndex + 1, idCardCount);
    }
    else if (cmdLower == "list" || cmdLower == "l") {
      Serial.println("\n📝 ID Cards:");
      for (int i = 0; i < idCardCount; i++) {
        Serial.printf("   %d. %s %s\n", i+1, idCardList[i].c_str(), 
                     (i == currentIdIndex) ? "← Next" : "");
      }
    }
    else if (cmd.indexOf("bp:") >= 0 || cmd.indexOf("pulse:") >= 0 || cmd.indexOf("id:") >= 0) {
      Serial.println("\n⚙️  Parsing custom data...");
      parseCommand(cmd);
    }
    else {
      Serial.println("❌ Unknown command. Type 'help' for commands.");
    }
  }
  
  delay(10);
}
