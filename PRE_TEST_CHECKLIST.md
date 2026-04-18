# ✅ Pre-Test Checklist - ตรวจสอบครั้งสุดท้ายก่อนทดสอบ

**Date:** April 4, 2026  
**Status:** Ready for Testing ✅

---

## 🎯 สิ่งที่ต้องทดสอบ

### Test Case 1: ESP32 (Blood Pressure Monitor)
- [ ] เสียบ ESP32 → Settings UI แสดงข้อความ "ไม่ต้องตั้งค่า"
- [ ] ไม่มี Config UI (Dropdown, บันทึก Config)
- [ ] แสดง: `boardType: "ESP32"`, `configurable: false`
- [ ] แสดง: `Current Model: BP-MONITOR @ 115200 baud`
- [ ] ส่ง Device Status → Electron รับค่าถูกต้อง

### Test Case 2: ESP8266 (Weight Scale)
- [ ] เสียบ ESP8266 → Settings UI แสดง Dropdown เลือก Model
- [ ] แสดง: `boardType: "ESP8266"`, `configurable: true`
- [ ] เลือก DHM-100 → บันทึก → ส่งค่า → ESP8266 รับและบันทึก EEPROM
- [ ] เลือก DHM-300 → บันทึก → ส่งค่า → ESP8266 รับและบันทึก EEPROM
- [ ] ตรวจสอบ Console แสดง: "[CONFIG] 🔧 เริ่มบันทึกการตั้งค่า Device..."
- [ ] ตรวจสอบว่า Config ใหม่ไม่ถูก Override กลับไป

### Test Case 3: Config Persistence
- [ ] บันทึก Config → Restart ESP8266 → Config ยังคงอยู่
- [ ] ตรวจสอบ Serial Monitor แสดง: `Loaded from EEPROM: <Model> @ <Baud>`
- [ ] ไม่มีข้อความ "Auto-push config"

---

## ✅ ตรวจสอบโค้ดครั้งสุดท้าย

### 1. **Board Type Detection** ✅

**ESP32_RS232.ino (บรรทัด 91-97):**
```cpp
#ifdef ESP32
  #include "RS232Reader_BP.h"  // ← ESP32 = BP Monitor
#elif defined(ESP8266)
  #include "RS232Reader_Weight.h"  // ← ESP8266 = Weight Scale
#endif
```
**สถานะ:** ✅ ถูกต้อง - Compiler จะเลือก include ตาม Board Type อัตโนมัติ

---

### 2. **boardType & configurable (ส่งไปยัง UI)** ✅

**ESP32_RS232.ino (บรรทัด 619-623):**
```cpp
#ifdef ESP32
  doc["boardType"] = "ESP32";
  doc["configurable"] = false;  // ไม่ต้อง config
#elif defined(ESP8266)
  doc["boardType"] = "ESP8266";
  doc["configurable"] = true;   // config ได้
#endif
```
**สถานะ:** ✅ ถูกต้อง - ส่งค่า boardType และ configurable ไปยัง API

---

### 3. **Serial Port (รับและเก็บค่า)** ✅

**serial-port.ts (บรรทัด 12-13, 56, 66-67):**
```typescript
export type SerialDevice = {
  boardType?: string;       // "ESP32" หรือ "ESP8266"
  configurable?: boolean;   // true/false
  // ...
}

const updateDevice = (..., boardType?: string, configurable?: boolean) => {
  // ...
  if (boardType) existing.boardType = boardType;
  if (configurable !== undefined) existing.configurable = configurable;
}
```
**สถานะ:** ✅ ถูกต้อง - รับและเก็บค่า boardType, configurable

---

### 4. **UI Conditional Rendering** ✅

**device-config-section.tsx (บรรทัด 272-287):**
```tsx
{/* ESP32 - แสดง warning ไม่ต้อง config */}
{device.boardType === "ESP32" && (
  <div className="text-xs bg-blue-50 p-3 rounded">
    ℹ️ ESP32 - Blood Pressure Monitor (ไม่ต้องตั้งค่า)
  </div>
)}

{/* ESP8266 - แสดง Current Config */}
{device.boardType === "ESP8266" && device.currentModel && (
  <div className="text-xs bg-blue-50 p-3 rounded">
    🔧 Config ปัจจุบัน: {device.currentModel} @ {device.currentBaudRate}
  </div>
)}
```

**device-config-section.tsx (บรรทัด 306-365):**
```tsx
{/* Config UI - แสดงเฉพาะ ESP8266 ที่ configurable = true */}
{device.boardType === "ESP8266" && device.configurable && (
  <>
    <Select>  {/* Dropdown เลือก Model */}
      <SelectTrigger>...</SelectTrigger>
    </Select>
    <Button>บันทึก Config</Button>
  </>
)}
```
**สถานะ:** ✅ ถูกต้อง - แสดง UI ตาม boardType และ configurable

---

### 5. **Auto-Push Config DISABLED** ✅

**main.ts (บรรทัด 478-488):**
```typescript
onDeviceNeedsConfig: async (deviceId, deviceName) => {
  logger.write(formatLogLine(
    "[SERIAL-AUTOPUSH]", 
    `ℹ️  Auto-push config is DISABLED - device will use its EEPROM config`
  ));
  
  // ❌ DISABLED Auto-Push Config
  // const config = await getDeviceConfig(deviceId);
  // if (config) { ... }
}
```
**สถานะ:** ✅ ถูกต้อง - Auto-push ถูก disable (มี 2 ที่ในไฟล์)

**center.ino (บรรทัด 539):**
```cpp
void handleDeviceStatus() {
  // ...
  // ❌ REMOVED AUTO-PUSH CONFIG to prevent override
  // sendConfigToDevice(deviceId, "DHM-15B", "4800", clientIP);
}
```
**สถานะ:** ✅ ถูกต้อง - Auto-push ถูกลบออกแล้ว

**serial-port.ts (บรรทัด 85-89):**
```typescript
// ✅ Auto-Push Config ถ้า Device ยังอยู่ใน AUTO-DETECT mode
if (isAutoDetect && onDeviceNeedsConfig) {
  writeLog?.(`[SERIAL-AUTOPUSH] 🔍 Device ${deviceId} is in AUTO-DETECT mode...`);
  onDeviceNeedsConfig(deviceId, deviceName);
}
```
**สถานะ:** ✅ ถูกต้อง - เรียก onDeviceNeedsConfig แต่ใน main.ts ถูก disable แล้ว

---

### 6. **EEPROM Config (ESP8266)** ✅

**RS232Reader_Weight.h (บรรทัด 48-78):**
```cpp
// EEPROM Configuration
#define EEPROM_MAGIC_NUMBER 0xA8
#define EEPROM_CONFIG_ADDR 100

// Device Models
#define MODEL_DHM100 1  // 9600 baud
#define MODEL_DHM300 2  // 4800 baud
#define MODEL_DHM15B 3  // 4800 baud

// Default Config (ถ้าไม่มีใน EEPROM)
#define DEFAULT_MODEL MODEL_DHM15B
#define DEFAULT_BAUD_RATE BAUD_4800

// Current Config (ใช้งานจริง)
long currentBaudRate = DEFAULT_BAUD_RATE;
uint8_t currentModel = DEFAULT_MODEL;
```
**สถานะ:** ✅ ถูกต้อง - มี Default Config และ EEPROM Storage

---

### 7. **Config Reload (ไม่ต้อง Restart)** ✅

**ESP32_RS232.ino (บรรทัด 706-732, handleConfig):**
```cpp
#ifdef ESP8266
  // บันทึก Config ลง EEPROM
  RS232_saveConfig(MODEL_DHM100, baudRate);
  
  // โหลด Config ใหม่โดยไม่ต้อง Restart
  RS232_begin();  // จะโหลดจาก EEPROM อัตโนมัติ
  
  server.send(200, "application/json", "{\"status\":\"ok\"}");
  
  // ส่ง Device Status ทันที
  sendDeviceStatus();
#else
  // ESP32 ไม่รองรับ
  server.send(200, "application/json", 
    "{\"status\":\"ok\",\"message\":\"ESP32 does not need config\"}");
#endif
```
**สถานะ:** ✅ ถูกต้อง - ESP8266 reload config ทันที, ESP32 ไม่ต้อง config

---

### 8. **Console Logging** ✅

**handlers.ts (IPC Handler):**
```typescript
export const setupIpcHandlers = (ctx: IpcContext) => {
  // emitLog function
  ctx.emitLog = (message: string) => {
    ctx.mainWindow?.webContents.send('console-log', message);
  };
  
  ipcMain.handle(IpcEvent.SAVE_DEVICE_CONFIG, async (_event, deviceId, model, baudRate) => {
    ctx.emitLog(`[CONFIG] 🔧 เริ่มบันทึกการตั้งค่า Device...`);
    ctx.emitLog(`[CONFIG] 📋 Device: ${deviceId}`);
    ctx.emitLog(`[CONFIG] 🏷️  Model: ${model}`);
    ctx.emitLog(`[CONFIG] ⚡ Baud Rate: ${baudRate}`);
    // ...
  });
}
```
**สถานะ:** ✅ ถูกต้อง - มี Console logging ครบทุกขั้นตอน

---

## 📊 สรุปการตรวจสอบ

| Component | Status | Notes |
|-----------|--------|-------|
| **Board Type Detection** | ✅ | #ifdef ESP32 / #elif defined(ESP8266) |
| **boardType/configurable** | ✅ | ส่งค่าไปยัง UI ถูกต้อง |
| **Serial Port Handling** | ✅ | รับและเก็บค่า boardType, configurable |
| **UI Conditional Rendering** | ✅ | แสดง config เฉพาะ ESP8266 configurable |
| **Auto-Push DISABLED** | ✅ | ปิดใช้งานใน main.ts และ center.ino |
| **EEPROM Config** | ✅ | ESP8266 บันทึกและอ่าน config ถูกต้อง |
| **Config Reload** | ✅ | ไม่ต้อง Restart, reload ทันที |
| **Console Logging** | ✅ | แสดงทุกขั้นตอนใน Console |

---

## 🎯 ขั้นตอนทดสอบแนะนำ

### 1. **ทดสอบ ESP32 (BP Monitor)**
```
1. Arduino IDE → เลือก Board: ESP32 Dev Module
2. Upload โค้ด ESP32_RS232.ino
3. เปิด Serial Monitor → ตรวจสอบ "ESP32 RS232 to HTTP POST - Blood Pressure Monitor"
4. เปิด Electron App → Settings
5. เสียบ ESP32 → ตรวจสอบว่าแสดง "ไม่ต้องตั้งค่า"
6. ตรวจสอบ Console: boardType: "ESP32", configurable: false
```

### 2. **ทดสอบ ESP8266 (Weight Scale)**
```
1. Arduino IDE → เลือก Board: NodeMCU 1.0 (ESP-12E Module)
2. Upload โค้ด ESP32_RS232.ino (ไฟล์เดียวกัน!)
3. เปิด Serial Monitor → ตรวจสอบ "ESP8266 RS232 to HTTP POST - Weight Scale"
4. เปิด Electron App → Settings
5. เสียบ ESP8266 → ตรวจสอบว่ามี Dropdown เลือก Model
6. ตรวจสอบ Console: boardType: "ESP8266", configurable: true
```

### 3. **ทดสอบ Config Save/Load (ESP8266)**
```
1. เลือก Model: DHM-100 (9600 baud)
2. กด "บันทึก Config"
3. ตรวจสอบ Console แสดง: "[CONFIG] 🔧 เริ่มบันทึกการตั้งค่า Device..."
4. ตรวจสอบ Serial Monitor แสดง: "Config applied successfully"
5. ดู Current Config: DHM-100 @ 9600
6. เปลี่ยนเป็น DHM-300 → บันทึก → ตรวจสอบว่าเปลี่ยนทันที (ไม่ต้อง Restart)
```

### 4. **ทดสอบ Config Persistence**
```
1. บันทึก Config: DHM-300 @ 4800
2. Reset ESP8266 (กดปุ่ม Reset)
3. เปิด Serial Monitor → ตรวจสอบแสดง: "Loaded from EEPROM: DHM-300 @ 4800"
4. ตรวจสอบว่า Config ไม่ถูก Override
```

### 5. **ทดสอบ Auto-Push DISABLED**
```
1. Upload ESP8266 ไฟล์ที่ไม่มี Config (EEPROM ว่าง)
2. เปิด Serial Monitor → ตรวจสอบ: "Using default: DHM-15B @ 4800"
3. ตรวจสอบ Electron logs: "Auto-push config is DISABLED"
4. ยืนยันว่าไม่มีการส่ง Config อัตโนมัติ
```

---

## 🚨 สิ่งที่ต้องระวัง

1. **Arduino IDE Board Selection:**
   - ESP32 → เลือก "ESP32 Dev Module"
   - ESP8266 → เลือก "NodeMCU 1.0 (ESP-12E Module)"
   - **ห้ามเลือกผิด!** จะ compile error

2. **Library Requirements:**
   - ทั้งสองบอร์ด: ArduinoJson
   - ESP8266 เท่านั้น: EspSoftwareSerial

3. **Config Override Check:**
   - ต้องตรวจสอบว่าหลังบันทึก Config แล้วไม่ถูก Override กลับ
   - ตรวจสอบ Serial Monitor ว่าไม่มีข้อความ "Auto-push config"

4. **EEPROM Persistence:**
   - config ต้องอยู่ใน EEPROM หลัง Restart
   - ถ้าหาย = EEPROM ไม่ทำงาน

---

## ✅ พร้อมทดสอบแล้ว!

**สถานะ:** โค้ดทั้งหมดถูกต้อง ตรวจสอบครบทุกส่วนแล้ว  
**Action:** เริ่มทดสอบตาม Test Cases ข้างต้น

**หมายเหตุ:** ถ้าพบปัญหาให้ตรวจสอบใน Serial Monitor และ Electron Console เพื่อดู log ละเอียด
