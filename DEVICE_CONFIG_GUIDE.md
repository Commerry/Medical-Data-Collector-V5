# Device Configuration Feature - User Guide

## ภาพรวม

ฟีเจอร์ Device Configuration ช่วยให้คุณสามารถกำหนด Model ของเครื่องวัดแต่ละตัวได้ผ่านหน้า Settings ของระบบ Medical Data Collector

### ✨ ข้อดี
- **ไม่สูญเสียข้อมูล**: ระบบจะใช้ Baud Rate ที่ถูกต้องตั้งแต่ต้น ไม่ต้องรอ Auto-Detection
- **รวดเร็ว**: ไม่ต้องรอ 3-6 วินาทีในการ Detect Baud Rate
- **แม่นยำ**: ไม่มีการสลับ Baud Rate ระหว่างการทำงาน
- **Persistent**: บันทึกลง EEPROM ไม่หายเมื่อปิด-เปิดเครื่อง

### 🔄 Backward Compatible
- ถ้าไม่กำหนด Model → ระบบจะทำงานแบบเดิม (Auto-Detection)
- ไม่กระทบการทำงานที่มีอยู่

---

## 📋 รายการ Model ที่รองรับ

| Model | Baud Rate | Features | Description |
|-------|-----------|----------|-------------|
| **DHM-15B** | 4800 | Weight, Height, BP | เครื่องวัดส่วนสูง น้ำหนัก ความดัน |
| **DHM-300** | 4800 | Weight, Height | เครื่องวัดส่วนสูง น้ำหนัก |
| **DHM-100** | 9600 | Weight, Height | เครื่องวัดส่วนสูง น้ำหนัก |

---

## 🖥️ วิธีการกำหนด Model ผ่าน UI

### ขั้นตอนที่ 1: เปิดหน้า Settings
1. เปิดโปรแกรม Medical Data Collector
2. คลิกที่เมนู **Settings** (หรือกดปุ่ม Settings ในหน้า Dashboard)

### ขั้นตอนที่ 2: มองหา Device Configuration Section
1. Scroll ลงมาจนเจอ **Device Configuration**
2. หากมีอุปกรณ์เชื่อมต่อ จะแสดงรายการอุปกรณ์ทั้งหมด

### ขั้นตอนที่ 3: เลือก Model ของเครื่อง
1. คลิกที่ dropdown **เลือก Model ของเครื่อง**
2. เลือก Model ที่ตรงกับเครื่องวัดของคุณ:
   - **DHM-15B** - เครื่องวัดส่วนสูง น้ำหนัก ความดัน (4800 baud)
   - **DHM-300** - เครื่องวัดส่วนสูง น้ำหนัก (4800 baud)
   - **DHM-100** - เครื่องวัดส่วนสูง น้ำหนัก (9600 baud)

### ขั้นตอนที่ 4: บันทึกการตั้งค่า
1. คลิกปุ่ม **Save**
2. รอจนระบบแสดงข้อความ **บันทึกการตั้งค่าสำเร็จ**
3. Configuration จะถูกบันทึกทั้งใน Database (SQLite) และ EEPROM ของ ESP8266

### ขั้นตอนที่ 5: ตรวจสอบการตั้งค่า
- หลังจากบันทึก จะเห็น Badge แสดง Model ที่เลือกอยู่ข้างชื่ออุปกรณ์
- วันที่อัพเดทล่าสุดจะแสดงด้านล่าง

---

## 🔧 วิธีการกำหนด Model ผ่าน Serial Monitor (สำหรับ ESP8266)

### คำสั่งที่ใช้ได้

```bash
CONFIG DHM-100    # กำหนดเป็น DHM-100 (9600 baud)
CONFIG DHM-300    # กำหนดเป็น DHM-300 (4800 baud)
CONFIG DHM-15B    # กำหนดเป็น DHM-15B (4800 baud)
CONFIG AUTO       # ลบ Config → ใช้ Auto-Detection
```

### ตัวอย่างการใช้งาน

1. เปิด Arduino IDE
2. เลือก Port ของ ESP8266
3. เปิด **Serial Monitor** (Ctrl+Shift+M)
4. ตั้ง Baud Rate เป็น **115200**
5. พิมพ์คำสั่ง เช่น `CONFIG DHM-15B` แล้วกด Enter
6. ESP8266 จะ Restart อัตโนมัติและใช้ Config ใหม่

### ผลลัพธ์ที่เห็นใน Serial Monitor

```
✅ กำหนด Device Model: DHM-15B
═══════════════════════════════════════
ESP8266 RS232 Reader (Configured Mode)
═══════════════════════════════════════
📡 RS232 Port: D7(RX) / D8(TX) @ 4800 baud
🎯 Device Model: DHM-15B

✅ EEPROM Config: ENABLED (Auto-Detection DISABLED)
   → ใช้ Baud Rate ตามที่กำหนดในระบบ
   → ไม่มีการสลับ Baud Rate อัตโนมัติ

📋 Data Formats:
   ✅ W:070.3 H:175.0     → Weight/Height
   ✅ 170070091           → BP 170/70, Pulse 91
```

---

## 🗑️ วิธีลบการตั้งค่า

### ผ่าน UI
1. เปิดหน้า **Settings** → **Device Configuration**
2. คลิกปุ่ม **Delete** ข้างอุปกรณ์ที่ต้องการลบ
3. ยืนยันการลบ
4. ระบบจะลบ Config และกลับไปใช้ Auto-Detection

### ผ่าน Serial Monitor
```bash
CONFIG AUTO
```

---

## ⚙️ Technical Details

### Database Schema
```sql
CREATE TABLE device_configs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT UNIQUE NOT NULL,
  device_name TEXT,
  device_model TEXT NOT NULL,
  baud_rate INTEGER NOT NULL,
  features TEXT,
  created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
  updated_at DATETIME DEFAULT CURRENT_TIMESTAMP
);
```

### EEPROM Structure (ESP8266)
```c
struct RS232Config {
  uint8_t magic;           // 0xA8 = มี Config
  uint8_t deviceModel;     // 1=DHM-100, 2=DHM-300, 3=DHM-15B
  long baudRate;           // 9600 หรือ 4800
  char reserved[8];        // สำรองไว้ขยายในอนาคต
};
```

### IPC Channels
```typescript
"device:get-config"       // ดึง Config ของอุปกรณ์ 1 ตัว
"device:set-config"       // บันทึก Config
"device:get-all-configs"  // ดึง Config ทั้งหมด
"device:delete-config"    // ลบ Config
```

---

## ❓ FAQ

### Q: ถ้าไม่กำหนด Model จะเกิดอะไรขึ้น?
A: ระบบจะทำงานแบบเดิม คือใช้ **Auto-Detection** ลอง 9600 baud 3 วินาที → 4800 baud 3 วินาที → ล็อคเมื่อเจอข้อมูลที่ถูกต้อง

### Q: Config จะหายเมื่อปิด-เปิดเครื่องหรือไม่?
A: **ไม่หาย** เพราะบันทึกใน EEPROM ของ ESP8266 และ SQLite ของ Windows

### Q: ถ้ากำหนด Model ผิดจะเกิดอะไรขึ้น?
A: จะอ่านค่าไม่ได้ เพราะ Baud Rate ไม่ตรง เช่น DHM-300 ต้องใช้ 4800 แต่กำหนดเป็น DHM-100 (9600) → แก้ไขโดยกำหนด Model ใหม่หรือใช้ `CONFIG AUTO`

### Q: สามารถกำหนด Model ได้ทีละหลายอุปกรณ์หรือไม่?
A: **ได้** แต่ละอุปกรณ์มี Device ID ต่างกัน สามารถกำหนด Model แยกกันได้

### Q: ถ้าต่อ ESP8266 หลายตัว จะกำหนด Model ได้ทั้งหมดหรือไม่?
A: **ได้** แต่ละ ESP8266 จะมี Device ID (MAC Address) ต่างกัน

---

## 🎯 Best Practices

1. **กำหนด Model ทันทีหลังติดตั้ง**: เพื่อไม่ให้สูญเสียข้อมูลจากการวัดครั้งแรก
2. **ตรวจสอบ Model ให้ถูกต้อง**: ดูที่ Name Plate ของเครื่องวัด
3. **ทดสอบหลังกำหนด**: วัดค่าทดสอบ 1-2 ครั้งเพื่อยืนยันว่าอ่านค่าได้ถูกต้อง
4. **สำรอง Config**: Export Database เป็นระยะเพื่อไม่ให้หาย Config
5. **ใช้ UI แทน Serial**: ง่ายกว่าและไม่ต้องเสียบสาย USB

---

## 🐛 Troubleshooting

### ปัญหา: ไม่เห็น Device ในรายการ
**วิธีแก้:**
- ตรวจสอบว่า Serial Port เชื่อมต่อถูกต้อง (Settings → Serial Section)
- ตรวจสอบว่า ESP8266 Online (ดูที่ Dashboard → Serial Devices)
- รอ 10 วินาทีให้ระบบตรวจจับอุปกรณ์

### ปัญหา: กด Save แล้วไม่มีอะไรเกิดขึ้น
**วิธีแก้:**
- ตรวจสอบว่าเลือก Model แล้ว (Dropdown ต้องไม่ว่าง)
- ตรวจสอบ Console (F12) ดู Error
- ลองปิด-เปิดโปรแกรมใหม่

### ปัญหา: หลัง Save แล้วอ่านค่าไม่ได้
**วิธีแก้:**
- ตรวจสอบว่า Model ถูกต้องกับเครื่องจริงหรือไม่
- ดู Serial Monitor ของ ESP8266 ว่าแสดง Baud Rate ตรงกับเครื่องหรือไม่
- ลองใช้ `CONFIG AUTO` แล้วให้ระบบ Auto-Detect ดูว่ามันล็อคที่ Baud ไหน
- เปรียบเทียบกับที่กำหนด → ถ้าไม่ตรงแสดงว่ากำหนด Model ผิด

---

## 📝 System Flow

```
User Action (UI)
    ↓
Save Button Click
    ↓
IPC: device:set-config
    ↓
SQLite: INSERT/UPDATE device_configs
    ↓
(Future) Send to ESP8266 via Serial/HTTP
    ↓
ESP8266: RS232_saveConfig()
    ↓
EEPROM: Write Config
    ↓
ESP8266: Restart
    ↓
RS232_begin() → Load Config
    ↓
Use Configured Baud Rate
    ↓
✅ No Data Loss!
```

---

## 📚 Related Files

### Frontend (React/Next.js)
- `src/components/settings/device-config-section.tsx` - UI Component
- `src/app/settings/page.tsx` - Settings Page

### Backend (Electron)
- `electron/database/schema.ts` - Database Schema
- `electron/ipc/events.ts` - IPC Channel Names
- `electron/ipc/handlers.ts` - IPC Request Handlers
- `electron/preload.ts` - IPC Channel Whitelist

### ESP8266 Firmware
- `esp32/ESP32_RS232/RS232Reader_Weight.h` - Main Reader with EEPROM Config
- `esp32/ESP32_RS232/ESP32_RS232.ino` - Serial Command Handler

---

## ✅ Summary

**Device Configuration Feature ช่วยให้:**
1. กำหนด Model ของเครื่องวัดผ่าน UI ได้ง่าย
2. ไม่สูญเสียข้อมูลจากการ Auto-Detection
3. ทำงานเร็วขึ้น (ไม่ต้องรอ Detect)
4. Config ถูกบันทึกและไม่หาย
5. Backward Compatible กับระบบเดิม

**ไม่กระทบการทำงานเดิม:**
- ถ้าไม่กำหนด Model → ทำงานแบบเดิม (Auto-Detection)
- ถ้ากำหนด Model → ใช้ Baud Rate ที่กำหนด (ไม่ Auto-Detect)
