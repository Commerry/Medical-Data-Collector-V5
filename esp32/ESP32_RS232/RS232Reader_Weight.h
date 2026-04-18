/**
 * RS232Reader_Weight.h
 * Multi-Device RS232 Reader for ESP8266
 * 
 * ⚠️ ใช้เฉพาะ ESP8266 เท่านั้น!
 * เหตุผล: ข้อมูล Text < 64 bytes ใช้ SoftwareSerial ได้
 * 
 * 🎯 รองรับเครื่อง:
 *   - DHM-100: 9600 baud (Weight/Height)
 *   - DHM-300: 4800 baud (Weight/Height)
 *   - DHM-15B: 4800 baud (Weight/Height + BP)
 * 
 * 🔧 โหมดการทำงาน: **FIXED BAUD RATE**
 *   - ใช้ค่า Config จากโปรแกรม (EEPROM) หรือ Default (DHM-15B @ 4800)
 *   - **ไม่มี Auto Detection** - ไม่สลับ Baud Rate
 *   - Config จาก UI → บันทึก EEPROM → Restart → ใช้ค่าใหม่
 * 
 * 📡 รูปแบบข้อมูล:
 *   - W:070.3 H:175.0 (Weight/Height)
 *   - 170070091 (BP: 170/70, Pulse: 91)
 *   - T365$ (อุณหภูมิ 36.5°C)
 * 
 * Pin: D7(RX), D8(TX)
 */

#ifndef RS232_READER_WEIGHT_H
#define RS232_READER_WEIGHT_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <EEPROM.h>

// ===== ESP8266 เท่านั้น =====
#ifdef ESP8266
  #include <SoftwareSerial.h>
  #define RS232_RX_PIN D7  // GPIO13 (RX)
  #define RS232_TX_PIN D8  // GPIO15 (TX)
  SoftwareSerial rs232Serial(RS232_RX_PIN, RS232_TX_PIN);
#else
  #error "RS232Reader_Weight.h รองรับเฉพาะ ESP8266! สำหรับ ESP32 ให้ใช้ RS232Reader_BP.h"
#endif

// ===== EEPROM Configuration =====
#define EEPROM_SIZE 512
#define EEPROM_MAGIC_NUMBER 0xA8    // เปลี่ยนจาก 0xAB เพื่อไม่ซ้ำกับ Config.h
#define EEPROM_CONFIG_ADDR 100      // เริ่มที่ byte 100 (ไม่ซ้ำกับ Config.h)

// ===== Device Model Types =====
#define MODEL_DHM100 1    // DHM-100: 9600 baud
#define MODEL_DHM300 2    // DHM-300: 4800 baud
#define MODEL_DHM15B 3    // DHM-15B: 4800 baud (with BP)

// ===== DEFAULT CONFIGURATION (ใช้ถ้าไม่มี Config จากโปรแกรม) =====
#define DEFAULT_MODEL MODEL_DHM15B    // ค่า Default: DHM-15B
#define DEFAULT_BAUD_RATE BAUD_4800   // ค่า Default: 4800 baud

// ===== EEPROM Config Structure =====
struct RS232Config {
  uint8_t magic;           // Magic number สำหรับตรวจสอบว่ามี config
  uint8_t deviceModel;     // Model ของเครื่อง (MODEL_DHM100, etc.)
  long baudRate;           // Baud rate ที่กำหนด
  char reserved[8];        // สำรองไว้ขยายในอนาคต
};

RS232Config savedConfig;

// ===== Baud Rate Configuration =====
#define BAUD_9600 9600  // DHM-100
#define BAUD_4800 4800  // DHM-300, DHM-15B

// ===== Wait Timeout =====
#define RS232_WAIT_COMPLETE_TIMEOUT 3000     // รอข้อมูลครบ 3 วินาที

// ===== Debug Configuration =====
#define DEBUG_DATA_VALIDATION true           // แสดง log การตรวจสอบข้อมูล

// ===== Current Baud Rate (ไม่ใช่ Auto-Detect) =====
long currentBaudRate = DEFAULT_BAUD_RATE;
uint8_t currentModel = DEFAULT_MODEL;

// ===== Variables =====
char rs232Buffer[2048];
int rs232BufferLen = 0;
unsigned long lastDataTime = 0;
unsigned long firstDataTime = 0;
int rs232ByteCount = 0;
int rs232ValidLineCount = 0;

// ===== Parsed Data =====
float parsedWeight = 0;
float parsedHeight = 0;
float parsedTemp = 0;
int parsedBP = 0;
int parsedBP2 = 0;
int parsedPulse = 0;
bool hasWeight = false;
bool hasHeight = false;
bool hasTemp = false;
bool hasBP = false;

// ===== Callback =====
void (*onDataReceived)(String jsonData) = nullptr;

// ===== Forward Declarations =====
void RS232_sendParsedData();
void RS232_resetParsed();
void RS232_resetAll();
bool RS232_isValidData(String data);
bool RS232_parseBP_DHM15B(String line);
void RS232_loadConfig();
void RS232_saveConfig(uint8_t model, long baud);
const char* RS232_getModelName(uint8_t model);

// ===== EEPROM Functions =====

// โหลด Config จาก EEPROM
void RS232_loadConfig() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(EEPROM_CONFIG_ADDR, savedConfig);
  
  if (savedConfig.magic == EEPROM_MAGIC_NUMBER) {
    Serial.println("✅ โหลด Config จาก EEPROM:");
    Serial.printf("   Model: %s\n", RS232_getModelName(savedConfig.deviceModel));
    Serial.printf("   Baud Rate: %ld\n", savedConfig.baudRate);
    
    // บันทึกค่าเก่าก่อนอัพเดต (สำหรับ debug)
    uint8_t oldModel = currentModel;
    long oldBaud = currentBaudRate;
    
    // ใช้ Config จาก EEPROM
    currentModel = savedConfig.deviceModel;
    currentBaudRate = savedConfig.baudRate;
    
    // แสดง log เฉพาะเมื่อมีการเปลี่ยนแปลง
    if (oldModel != currentModel || oldBaud != currentBaudRate) {
      Serial.println("🔄 Config เปลี่ยนแปลง:");
      Serial.printf("   เดิม: %s @ %ld baud\n", RS232_getModelName(oldModel), oldBaud);
      Serial.printf("   ใหม่: %s @ %ld baud\n", RS232_getModelName(currentModel), currentBaudRate);
    }
  } else {
    Serial.println("ℹ️  ไม่พบ Config ใน EEPROM");
    Serial.printf("   กำลังใช้: %s @ %ld baud\n", RS232_getModelName(currentModel), currentBaudRate);
    
    // ไม่บังคับใช้ DEFAULT - ให้ใช้ค่าที่มีอยู่ (อาจมาจาก initialization หรือการตั้งค่าก่อนหน้า)
    // currentModel และ currentBaudRate จะใช้ค่าที่ถูกกำหนดไว้แล้วจากการ initialization
    
    savedConfig.magic = 0;
    savedConfig.deviceModel = currentModel;
    savedConfig.baudRate = currentBaudRate;
  }
}

// บันทึก Config ลง EEPROM
void RS232_saveConfig(uint8_t model, long baud) {
  savedConfig.magic = EEPROM_MAGIC_NUMBER;
  savedConfig.deviceModel = model;
  savedConfig.baudRate = baud;
  
  EEPROM.put(EEPROM_CONFIG_ADDR, savedConfig);
  EEPROM.commit();
  
  Serial.println("✅ บUNKNOWNg ลง EEPROM:");
  Serial.printf("   Model: %s\n", RS232_getModelName(model));
  Serial.printf("   Baud Rate: %ld\n", baud);
}

// Get Model Name
const char* RS232_getModelName(uint8_t model) {
  switch (model) {
    case MODEL_DHM100: return "DHM-100";
    case MODEL_DHM300: return "DHM-300";
    case MODEL_DHM15B: return "DHM-15B";
    default: return "AUTO-DETECT";
  }
}

// ===== Helper: ตรวจสอบว่าเป็น Valid Data หรือไม่ =====
bool RS232_isValidData(String data) {
  data.trim();
  if (data.length() == 0) return false;
  
  // Check 1: Weight/Height format (W: หรือ H:)
  if (data.indexOf("W:") >= 0 || data.indexOf("H:") >= 0) {
    return true;
  }
  
  // Check 2: Temperature format (Txxx$)
  if (data.indexOf("T") >= 0 && data.indexOf("$") >= 0) {
    return true;
  }
  
  // Check 3: BP format (DHM-15B: 9 หลักพอดี)
  // รูปแบบ: "B109072092$" หรือ "109072092$" หรือ "109072092"
  String cleanData = data;
  
  // ลบ B นำหน้า (ถ้ามี)
  if (cleanData.startsWith("B") || cleanData.startsWith("b")) {
    cleanData = cleanData.substring(1);
  }
  
  // ลบ $ ท้าย (ถ้ามี)
  while (cleanData.endsWith("$")) {
    cleanData = cleanData.substring(0, cleanData.length() - 1);
  }
  
  // ตรวจสอบว่ามี 9 หลักพอดี และเป็นตัวเลขทั้งหมด
  if (cleanData.length() == 9) {
    bool allDigits = true;
    for (int i = 0; i < 9; i++) {
      if (cleanData[i] < '0' || cleanData[i] > '9') {
        allDigits = false;
        break;
      }
    }
    if (allDigits) {
      return true;
    }
  }
  
  return false;
}

// ===== Helper: Parse BP จาก DHM-15B =====
bool RS232_parseBP_DHM15B(String line) {
  line.trim();
  
  Serial.printf("[BP-PARSE] Original: '%s'\n", line.c_str());
  
  // DHM-15B Format: แบ่งเป็น 3 หลัก + 3 หลัก + 3 หลัก = 9 หลัก
  // ตัวอย่าง: "109072092"
  //   - หลัก 0-2: SBP = 109 (ความดันบน)
  //   - หลัก 3-5: DBP = 072 = 72 (ความดันล่าง)
  //   - หลัก 6-8: Pulse = 092 = 92 (ชีพจร)
  
  // ตัวอย่าง: "109110112"
  //   - SBP = 109
  //   - DBP = 110
  //   - Pulse = 112
  
  // ===== ขั้นตอน 1: ทำความสะอาดข้อมูล =====
  String cleanLine = line;
  
  // ลบ B นำหน้า (ถ้ามี)
  if (cleanLine.startsWith("B") || cleanLine.startsWith("b")) {
    cleanLine = cleanLine.substring(1);
    Serial.printf("[BP-PARSE] Remove 'B': '%s'\n", cleanLine.c_str());
  }
  
  // ลบ $ ท้าย (ถ้ามี)
  while (cleanLine.endsWith("$")) {
    cleanLine = cleanLine.substring(0, cleanLine.length() - 1);
  }
  Serial.printf("[BP-PARSE] Clean: '%s' (length=%d)\n", cleanLine.c_str(), cleanLine.length());
  
  // ===== ขั้นตอน 2: ตรวจสอบความยาวต้องเป็น 9 หลักพอดี =====
  if (cleanLine.length() != 9) {
    Serial.printf("[BP-PARSE] ERROR: Invalid length %d (expected 9)\n", cleanLine.length());
    return false;
  }
  
  // ===== ขั้นตอน 3: ตรวจสอบว่าเป็นตัวเลขทั้งหมด =====
  for (int i = 0; i < 9; i++) {
    if (cleanLine[i] < '0' || cleanLine[i] > '9') {
      Serial.printf("[BP-PARSE] ERROR: Not a digit at position %d: '%c'\n", i, cleanLine[i]);
      return false;
    }
  }
  
  // ===== ขั้นตอน 4: แยกค่า 3 หลัก + 3 หลัก + 3 หลัก =====
  String sbpStr = cleanLine.substring(0, 3);    // หลัก 0-2: SBP
  String dbpStr = cleanLine.substring(3, 6);    // หลัก 3-5: DBP
  String pulseStr = cleanLine.substring(6, 9);  // หลัก 6-8: Pulse
  
  Serial.printf("[BP-PARSE] SBP string: '%s'\n", sbpStr.c_str());
  Serial.printf("[BP-PARSE] DBP string: '%s'\n", dbpStr.c_str());
  Serial.printf("[BP-PARSE] Pulse string: '%s'\n", pulseStr.c_str());
  
  // ===== ขั้นตอน 5: แปลงเป็นตัวเลข =====
  parsedBP = sbpStr.toInt();
  parsedBP2 = dbpStr.toInt();
  parsedPulse = pulseStr.toInt();
  hasBP = true;
  
  Serial.println("   ✅ 💉 ความดัน (DHM-15B):");
  Serial.printf("      Raw: %s\n", line.c_str());
  Serial.printf("      SBP: %d mmHg\n", parsedBP);
  Serial.printf("      DBP: %d mmHg\n", parsedBP2);
  Serial.printf("      Pulse: %d bpm\n", parsedPulse);
  
  return true;
}

// ===== ฟังก์ชันเริ่มต้น =====
void RS232_begin() {
  // โหลด Config (จะใช้ Default ถ้าไม่มี EEPROM Config)
  RS232_loadConfig();
  
  // ปิด Serial port เดิม (ถ้ามี) ก่อนเปิดใหม่
  rs232Serial.end();
  delay(100);  // รอให้ port ปิดสนิท
  
  // Reset buffer และ parsed data ทั้งหมด
  RS232_resetAll();
  
  // เริ่ม Serial ที่ Baud Rate ที่กำหนด
  rs232Serial.begin(currentBaudRate);
  
  Serial.println("\n╔════════════════════════════════════════════════════════════════════════════╗");
  Serial.println("║                        ESP8266 RS232 Reader                                ║");
  Serial.println("╚════════════════════════════════════════════════════════════════════════════╝");
  Serial.printf("📡 RS232 Port: D7(RX) / D8(TX) @ %ld baud\n", currentBaudRate);
  Serial.printf("🎯 Device Model: %s\n", RS232_getModelName(currentModel));
  
  if (savedConfig.magic == EEPROM_MAGIC_NUMBER) {
    Serial.println("\n📋 ใช้ Config ที่บันทึกไว้:");
    Serial.printf("   Model: %s, Baud: %ld\n", RS232_getModelName(currentModel), currentBaudRate);
  } else {
    Serial.println("\n📋 Config ปัจจุบัน:");
    Serial.printf("   Model: %s, Baud: %ld\n", RS232_getModelName(currentModel), currentBaudRate);
    Serial.println("   (สามารถเปลี่ยนได้จาก Settings UI)");
  }
  
  Serial.println("\n📋 Data Formats:");
  if (currentModel == MODEL_DHM100) {
    Serial.println("   ✅ W:070.3 H:175.0     → Weight/Height (DHM-100)");
  } else if (currentModel == MODEL_DHM300) {
    Serial.println("   ✅ W:070.3 H:175.0     → Weight/Height (DHM-300)");
  } else if (currentModel == MODEL_DHM15B) {
    Serial.println("   ✅ W:070.3 H:175.0     → Weight/Height");
    Serial.println("   ✅ 170070091           → BP 170/70, Pulse 91");
  }
  Serial.println("═══════════════════════════════════════════════════════════════════════════════\n");
  
  rs232Serial.setTimeout(5000);
  lastDataTime = millis();
}

// ===== ตั้งค่า Callback =====
void RS232_setCallback(void (*callback)(String)) {
  onDataReceived = callback;
}

// ===== Reset ค่า =====
void RS232_resetParsed() {
  parsedWeight = 0;
  parsedHeight = 0;
  parsedTemp = 0;
  parsedBP = 0;
  parsedBP2 = 0;
  parsedPulse = 0;
  hasWeight = false;
  hasHeight = false;
  hasTemp = false;
  hasBP = false;
  firstDataTime = 0;
}

// ===== Reset Buffer และ Parsed Data ทั้งหมด =====
void RS232_resetAll() {
  // Reset buffer
  memset(rs232Buffer, 0, sizeof(rs232Buffer));
  rs232BufferLen = 0;
  rs232ByteCount = 0;
  rs232ValidLineCount = 0;
  lastDataTime = millis();
  
  // Reset parsed data
  RS232_resetParsed();
  
  Serial.println("🔄 Reset all buffers and parsed data");
}

// ===== Parse Text =====
void RS232_parseLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  
  Serial.println("📥 RS232 Line: " + line);
  
  // ===== ตรวจสอบว่าเป็น BP format (DHM-15B) หรือไม่ =====
  // รูปแบบ: "B108069089$" หรือ "108069089$" หรือ "B108069089$$"
  String testLine = line;
  
  // ลบ B นำหน้า (ถ้ามี)
  if (testLine.startsWith("B") || testLine.startsWith("b")) {
    testLine = testLine.substring(1);
    Serial.printf("[PARSE] Removed 'B': '%s'\n", testLine.c_str());
  }
  
  // ลบ $ ท้าย (ถ้ามี)
  while (testLine.endsWith("$")) {
    testLine = testLine.substring(0, testLine.length() - 1);
  }
  Serial.printf("[PARSE] Clean line: '%s' (length=%d)\n", testLine.c_str(), testLine.length());
  
  // ตรวจสอบว่ามี 9 หลักพอดี และเป็นตัวเลขทั้งหมด
  if (testLine.length() == 9) {
    bool allDigits = true;
    
    for (int i = 0; i < 9; i++) {
      if (testLine[i] < '0' || testLine[i] > '9') {
        allDigits = false;
        break;
      }
    }
    
    Serial.printf("[PARSE] allDigits=%d\n", allDigits);
    
    if (allDigits) {
      Serial.println("[PARSE] ✅ Detected BP format (9 digits)! Calling RS232_parseBP_DHM15B...");
      if (RS232_parseBP_DHM15B(testLine)) {
        if (firstDataTime == 0) firstDataTime = millis();
        Serial.println("   ✅ ได้ข้อมูล BP → ส่งทันที");
        RS232_sendParsedData();
        return;
      } else {
        Serial.println("[PARSE] ❌ RS232_parseBP_DHM15B failed");
      }
    } else {
      Serial.println("[PARSE] ❌ Not BP format (not all digits)");
    }
  } else {
    Serial.printf("[PARSE] Not BP format (length=%d, expected 9)\n", testLine.length());
  }
  
  // Parse W:xxx.x
  int wIdx = line.indexOf("W:");
  if (wIdx >= 0) {
    String wStr = "";
    for (int i = wIdx + 2; i < (int)line.length(); i++) {
      char c = line[i];
      if (c == ' ' || c == '\t') break;
      if ((c >= '0' && c <= '9') || c == '.') wStr += c;
    }
    if (wStr.length() > 0) {
      parsedWeight = wStr.toFloat();
      hasWeight = true;
      Serial.printf("   ⚖️  น้ำหนัก: %.1f kg\n", parsedWeight);
      if (firstDataTime == 0) firstDataTime = millis();
      
      if (hasHeight) {
        Serial.println("   ✅ ได้ข้อมูลครบ (Weight + Height) → ส่งทันที");
        RS232_sendParsedData();
        return;
      }
    }
  }
  
  // Parse H:xxx.x
  int hIdx = line.indexOf("H:");
  if (hIdx >= 0) {
    String hStr = "";
    for (int i = hIdx + 2; i < (int)line.length(); i++) {
      char c = line[i];
      if (c == ' ' || c == '\t') break;
      if ((c >= '0' && c <= '9') || c == '.') hStr += c;
    }
    if (hStr.length() > 0) {
      parsedHeight = hStr.toFloat();
      hasHeight = true;
      Serial.printf("   📏 ส่วนสูง: %.1f cm\n", parsedHeight);
      if (firstDataTime == 0) firstDataTime = millis();
      
      if (hasWeight) {
        Serial.println("   ✅ ได้ข้อมูลครบ (Weight + Height) → ส่งทันที");
        RS232_sendParsedData();
        return;
      }
    }
  }
  
  // Parse Txxx$ (อุณหภูมิ)
  int tIdx = line.indexOf("T");
  while (tIdx >= 0) {
    int dollarIdx = line.indexOf("$", tIdx + 1);
    if (dollarIdx > tIdx + 1) {
      String tStr = line.substring(tIdx + 1, dollarIdx);
      bool allDigits = true;
      for (int i = 0; i < (int)tStr.length(); i++) {
        if (tStr[i] < '0' || tStr[i] > '9') { allDigits = false; break; }
      }
      if (allDigits && tStr.length() >= 2) {
        parsedTemp = tStr.toFloat() / 10.0;
        hasTemp = true;
        Serial.printf("   🌡️  อุณหภูมิ: %.1f °C\n", parsedTemp);
        
        if (hasWeight || hasHeight) {
          Serial.println("   ✅ ได้ข้อมูลครบ (พร้อม Temp) → ส่งทันที");
          RS232_sendParsedData();
        } else {
          StaticJsonDocument<256> doc;
          doc["temp"] = parsedTemp;
          String jsonStr;
          serializeJson(doc, jsonStr);
          if (onDataReceived != nullptr) {
            onDataReceived(jsonStr);
          }
          parsedTemp = 0;
          hasTemp = false;
        }
        break;
      }
    }
    tIdx = line.indexOf("T", tIdx + 1);
  }
}

// ===== สร้าง JSON =====
void RS232_sendParsedData() {
  if (!hasWeight && !hasHeight && !hasTemp && !hasBP) return;
  
  StaticJsonDocument<512> doc;
  
  // ส่ง BP (รวม SBP/DBP เป็น "120/80" + Pulse)
  if (hasBP) {
    // สร้าง BP string แบบรวม: "SBP/DBP"
    char bpCombined[16];
    sprintf(bpCombined, "%d/%d", parsedBP, parsedBP2);
    
    doc["deviceType"] = "blood_pressure";
    doc["bp"] = String(bpCombined);  // ส่งเป็น "108/69"
    doc["pulse"] = parsedPulse;      // ส่งแยก: 89
    
    String jsonStr;
    serializeJson(doc, jsonStr);
    
    Serial.println("\n📦 สร้าง JSON (BP Data):");
    serializeJsonPretty(doc, Serial);
    Serial.println();
    Serial.printf("✅ ส่งข้อมูล: BP=%s, Pulse=%d\n", bpCombined, parsedPulse);
    
    if (onDataReceived != nullptr) {
      onDataReceived(jsonStr);
    }
    
    RS232_resetParsed();
    return;
  }
  
  // ส่ง Weight/Height
  if (hasWeight || hasHeight) {
    doc["deviceType"] = "weight_height";
    if (hasWeight) doc["weight"] = parsedWeight;
    if (hasHeight) doc["height"] = parsedHeight;
    if (hasTemp) doc["temp"] = parsedTemp;
    
    String jsonStr;
    serializeJson(doc, jsonStr);
    
    Serial.println("\n📦 สร้าง JSON (Weight/Height):");
    serializeJsonPretty(doc, Serial);
    Serial.println();
    
    if (onDataReceived != nullptr) {
      onDataReceived(jsonStr);
    }
    
    RS232_resetParsed();
    return;
  }
  
  // Fallback: ส่ง temp เดี่ยว
  if (hasTemp) {
    doc["temp"] = parsedTemp;
    String jsonStr;
    serializeJson(doc, jsonStr);
    if (onDataReceived != nullptr) {
      onDataReceived(jsonStr);
    }
    RS232_resetParsed();
  }
}

// ===== MAIN LOOP - อ่านข้อมูล (FIXED BAUD RATE) =====
void RS232_loop() {
  // ตรวจสอบว่ามีข้อมูลหรือไม่ (Fixed Baud Rate - ไม่สลับ)
  if (rs232Serial.available() > 0) {
    size_t bytesRead = rs232Serial.readBytesUntil('\n', rs232Buffer, sizeof(rs232Buffer) - 1);
    
    if (bytesRead > 0) {
      rs232Buffer[bytesRead] = '\0';
      rs232ByteCount += bytesRead;
      lastDataTime = millis();
      
      String dataStr = String(rs232Buffer);
      dataStr.trim();
      
      bool isValid = RS232_isValidData(dataStr);
      
      if (isValid) {
        Serial.println("\n═══════════════════════════════════════════════════════════════════════════");
        Serial.printf("🔍 Model: %s @ %ld baud (FIXED)\n", RS232_getModelName(currentModel), currentBaudRate);
        Serial.println(rs232Buffer);
        Serial.println("═══════════════════════════════════════════════════════════════════════════");
        Serial.printf("📊 รับข้อมูล: %d bytes (Total: %d bytes)\n\n", bytesRead, rs232ByteCount);
        
        rs232ValidLineCount++;
        lastDataTime = millis();
        RS232_parseLine(dataStr);
        
        Serial.println("═══════════════════════════════════════════════════════════════════════════\n");
      } else {
        Serial.println("\n❌ Invalid data (garbage):");
        Serial.println(rs232Buffer);
        Serial.printf("   Current: %s @ %ld baud\n\n", RS232_getModelName(currentModel), currentBaudRate);
      }
    }
  }
  
  // Timeout - ส่งข้อมูลที่มี
  if ((hasWeight || hasHeight) && firstDataTime > 0) {
    if (millis() - firstDataTime >= RS232_WAIT_COMPLETE_TIMEOUT) {
      Serial.println("   ⏱️  Timeout (3 วินาที) → ส่งข้อมูลที่มี");
      if (hasWeight && !hasHeight) {
        Serial.println("   ⚠️  มีแค่ Weight (ไม่มี Height)");
      } else if (!hasWeight && hasHeight) {
        Serial.println("   ⚠️  มีแค่ Height (ไม่มี Weight)");
      }
      RS232_sendParsedData();
    }
  }
}

// ===== สถิติ =====
int RS232_getByteCount() {
  return rs232ByteCount;
}

int RS232_getValidLineCount() {
  return rs232ValidLineCount;
}

unsigned long RS232_getLastDataTime() {
  return lastDataTime;
}

long RS232_getCurrentBaudRate() {
  return currentBaudRate;
}

int RS232_getValidDataCount() {
  return rs232ValidLineCount;
}

#endif
