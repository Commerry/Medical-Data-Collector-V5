import type { IpcMain } from "electron";
import { IPC_CHANNELS, IPC_EVENTS } from "./events";
import type { AppConfig } from "../config/app-config";
import type { SqliteDb } from "../database/sqlite";
import { createMySqlPool, testMySqlConnection } from "../database/mysql";
import { sqliteAll, sqliteGet, sqliteRun } from "../database/sqlite";
import { listSerialPorts } from "../serial/serial-port";
import type { SerialDevice } from "../serial/serial-port";
import * as os from "os";
import * as https from "https";

export type IpcContext = {
  sqlite: SqliteDb;
  getConfig: () => AppConfig;
  setConfig: (partial: Partial<AppConfig>) => void;
  updateMySqlPool: (config: AppConfig["database"]) => void;
  restartSerialPort: (config: AppConfig["serial"]) => Promise<void>;
  sendSerialCommand: (command: string) => Promise<boolean>;
  // getBrokerStatus: () => { running: boolean; port: number };
  // getBrokerClients: () => { clientId: string; ip: string | null }[];
  getSerialStatus: () => { connected: boolean; portName: string };
  getSerialDevices: () => SerialDevice[];
  getMySqlStatus: () => { connected: boolean };
  resetSqliteDb: () => void;
  emitLog: (message: string, level?: 'info' | 'warn' | 'error') => void;
};

export const registerIpcHandlers = (ipcMain: IpcMain, ctx: IpcContext) => {
  ipcMain.handle(IPC_CHANNELS.CONFIG_GET_ALL, () => ctx.getConfig());

  ipcMain.handle(IPC_CHANNELS.CONFIG_SET, async (_event, partial: Partial<AppConfig>) => {
    ctx.setConfig(partial);
    const config = ctx.getConfig();
    
    // Restart MySQL pool if database config changed
    if (partial.database) {
      ctx.updateMySqlPool(config.database);
    }
    
    // Restart serial port if serial config changed
    if (partial.serial) {
      await ctx.restartSerialPort(config.serial);
    }
    
    return config;
  });

  ipcMain.handle(
    IPC_CHANNELS.DB_TEST_CONNECTION,
    async (_event, payload: AppConfig["database"]) => {
      const pool = createMySqlPool({
        host: payload.host,
        port: payload.port,
        user: payload.username,
        password: payload.password,
        database: payload.database
      });
      try {
        await testMySqlConnection(pool);
        return { ok: true };
      } catch (error) {
        const message = error instanceof Error ? error.message : "unknown_error";
        return { ok: false, error: message };
      } finally {
        await pool.end();
      }
    }
  );

  ipcMain.handle(IPC_CHANNELS.DB_GET_STATUS, () => ctx.getMySqlStatus());

  ipcMain.handle(IPC_CHANNELS.DB_RESET_SQLITE, () => {
    ctx.resetSqliteDb();
    return { ok: true };
  });

  // ipcMain.handle(IPC_CHANNELS.MQTT_GET_STATUS, () => ctx.getBrokerStatus());
  // ipcMain.handle(IPC_CHANNELS.MQTT_GET_CLIENTS, () => ctx.getBrokerClients());
  // ipcMain.handle(IPC_CHANNELS.MQTT_GET_CREDENTIALS, () => ctx.getConfig().mqtt);

  ipcMain.handle(IPC_CHANNELS.SERIAL_GET_STATUS, () => ctx.getSerialStatus());
  ipcMain.handle(IPC_CHANNELS.SERIAL_GET_DEVICES, () => ctx.getSerialDevices());
  ipcMain.handle(IPC_CHANNELS.SERIAL_GET_PORTS, async () => {
    const ports = await listSerialPorts();
    return ports;
  });
  
  ipcMain.handle(IPC_CHANNELS.SERIAL_TEST_DEVICE, async (_event, deviceId: string) => {
    try {
      const devices = ctx.getSerialDevices();
      const device = devices.find(d => d.deviceId === deviceId);
      if (!device) {
        return { success: false, message: "Device not found" };
      }
      // Test โดยการเช็คว่า device online และ lastSeen ใหม่กว่า 10 วินาที
      const timeSinceLastSeen = Date.now() - new Date(device.lastSeen).getTime();
      const isRecent = timeSinceLastSeen < 10000; // 10 seconds
      
      return {
        success: device.online && isRecent,
        message: device.online && isRecent 
          ? "Device is online and responding" 
          : device.online 
            ? `Device inactive for ${Math.round(timeSinceLastSeen / 1000)}s`
            : "Device is offline",
        lastSeen: device.lastSeen,
        timeSinceLastSeen
      };
    } catch (error) {
      const message = error instanceof Error ? error.message : "Unknown error";
      return { success: false, message };
    }
  });

  // Device Configuration Handlers
  ipcMain.handle(IPC_CHANNELS.DEVICE_GET_CONFIG, (_event, deviceId: string) => {
    return sqliteGet(
      ctx.sqlite,
      "SELECT * FROM device_configs WHERE device_id = ?",
      [deviceId]
    );
  });

  ipcMain.handle(IPC_CHANNELS.DEVICE_GET_ALL_CONFIGS, () => {
    return sqliteAll(ctx.sqlite, "SELECT * FROM device_configs ORDER BY updated_at DESC");
  });

  ipcMain.handle(
    IPC_CHANNELS.DEVICE_SET_CONFIG,
    async (
      _event,
      payload: {
        deviceId: string;
        deviceName?: string;
        deviceModel: string;
        baudRate: number;
        features?: string;
      }
    ) => {
      try {
        const { deviceId, deviceName, deviceModel, baudRate, features } = payload;
        
        ctx.emitLog(`[CONFIG] 🔧 เริ่มบันทึกการตั้งค่า Device: ${deviceId}`, 'info');
        ctx.emitLog(`[CONFIG] 📋 Model: ${deviceModel}, Baud Rate: ${baudRate}`, 'info');
        
        // Check if config exists
        const existing = sqliteGet(
          ctx.sqlite,
          "SELECT id FROM device_configs WHERE device_id = ?",
          [deviceId]
        );

        if (existing) {
          // Update existing config
          sqliteRun(
            ctx.sqlite,
            `UPDATE device_configs 
             SET device_name = ?, device_model = ?, baud_rate = ?, features = ?, updated_at = CURRENT_TIMESTAMP
             WHERE device_id = ?`,
            [deviceName || null, deviceModel, baudRate, features || null, deviceId]
          );
          ctx.emitLog(`[CONFIG] 💾 อัพเดทการตั้งค่าในฐานข้อมูลสำเร็จ`, 'info');
        } else {
          // Insert new config
          sqliteRun(
            ctx.sqlite,
            `INSERT INTO device_configs (device_id, device_name, device_model, baud_rate, features)
             VALUES (?, ?, ?, ?, ?)`,
            [deviceId, deviceName || null, deviceModel, baudRate, features || null]
          );
          ctx.emitLog(`[CONFIG] 💾 บันทึกการตั้งค่าในฐานข้อมูลสำเร็จ`, 'info');
        }

        // ส่งคำสั่ง Config ไปยัง ESP32 Center ผ่าน Serial
        const command = `DEVICE_CONFIG:${deviceId}:${deviceModel}:${baudRate}`;
        
        // ตรวจสอบว่า Serial Port เชื่อมต่ออยู่หรือไม่
        const serialStatus = ctx.getSerialStatus();
        ctx.emitLog(`[CONFIG] 🔌 ตรวจสอบสถานะ Serial Port...`, 'info');
        ctx.emitLog(`[CONFIG] Serial Port: ${serialStatus.portName}, Connected: ${serialStatus.connected}`, 'info');
        
        if (!serialStatus.connected) {
          ctx.emitLog(`[CONFIG] ❌ Serial Port ไม่ได้เชื่อมต่อ! กรุณาเชื่อมต่อ Serial Port ในหน้า Settings`, 'error');
          return { ok: true, warning: "Config saved to database but not sent to device (Serial Port disconnected)" };
        }
        
        ctx.emitLog(`[CONFIG] 📤 กำลังส่งคำสั่งไปยัง ESP32 Center...`, 'info');
        ctx.emitLog(`[CONFIG] Command: ${command}`, 'info');
        
        const sendResult = await ctx.sendSerialCommand(command);
        
        if (sendResult) {
          ctx.emitLog(`[CONFIG] ✅ ส่งคำสั่งสำเร็จ! Device ${deviceId} จะใช้ Model: ${deviceModel} @ ${baudRate} baud`, 'info');
          return { ok: true, message: `Config sent to ${deviceId}` };
        } else {
          ctx.emitLog(`[CONFIG] ❌ ส่งคำสั่งไม่สำเร็จ! กรุณาตรวจสอบการเชื่อมต่อ Serial Port`, 'error');
          return { ok: false, error: "Failed to send serial command" };
        }
      } catch (error) {
        const message = error instanceof Error ? error.message : "Unknown error";
        ctx.emitLog(`[CONFIG] ❌ เกิดข้อผิดพลาด: ${message}`, 'error');
        return { ok: false, error: message };
      }
    }
  );

  ipcMain.handle(IPC_CHANNELS.DEVICE_DELETE_CONFIG, (_event, deviceId: string) => {
    sqliteRun(ctx.sqlite, "DELETE FROM device_configs WHERE device_id = ?", [deviceId]);
    return { ok: true };
  });

  ipcMain.handle(IPC_CHANNELS.SESSION_GET_ACTIVE, () => {
    try {
      return sqliteGet(
        ctx.sqlite,
        `SELECT * FROM active_sessions
         ORDER BY COALESCE(last_update, session_start) DESC
         LIMIT 1`
      );
    } catch (_error) {
      return sqliteGet(
        ctx.sqlite,
        `SELECT * FROM active_sessions
         ORDER BY COALESCE(last_update, session_start) DESC
         LIMIT 1`
      );
    }
  });

  ipcMain.handle(IPC_CHANNELS.SESSION_GET_ALL, () => {
    return sqliteAll(ctx.sqlite, "SELECT * FROM active_sessions ORDER BY last_update DESC");
  });

  ipcMain.handle(
    IPC_CHANNELS.HISTORY_GET_VISITS,
    (_event, payload?: { startDate?: string; endDate?: string; idcard?: string }) => {
      const filters = payload ?? {};
      const clauses: string[] = [];
      const params: unknown[] = [];
      if (filters.startDate) {
        clauses.push("date(sync_timestamp) >= date(?)");
        params.push(filters.startDate);
      }
      if (filters.endDate) {
        clauses.push("date(sync_timestamp) <= date(?)");
        params.push(filters.endDate);
      }
      if (filters.idcard) {
        clauses.push("idcard = ?");
        params.push(filters.idcard);
      }

      const where = clauses.length ? `WHERE ${clauses.join(" AND ")}` : "";
      return sqliteAll(
        ctx.sqlite,
        `SELECT * FROM sync_history ${where} ORDER BY sync_timestamp DESC LIMIT 200`,
        params
      );
    }
  );

  ipcMain.handle(IPC_CHANNELS.SYSTEM_GET_INFO, () => {
    const hostname = os.hostname();
    const networkInterfaces = os.networkInterfaces();
    
    // หา IP address ที่เป็น IPv4 และไม่ใช่ loopback
    let ip = "";
    for (const interfaceName of Object.keys(networkInterfaces)) {
      const addresses = networkInterfaces[interfaceName];
      if (addresses) {
        for (const addr of addresses) {
          if (addr.family === "IPv4" && !addr.internal) {
            ip = addr.address;
            break;
          }
        }
      }
      if (ip) break;
    }
    
    return { hostname, ip };
  });

  ipcMain.handle(
    IPC_CHANNELS.SYSTEM_REGISTER_TO_API,
    (_event, payload: { pCUCode: string; hostname: string; iP: string }) => {
      return new Promise((resolve) => {
        const postData = JSON.stringify(payload);
        
        const options = {
          hostname: "webapp.pfpintranet.com",
          port: 443,
          path: "/mdc-api/api/mdc",
          method: "POST",
          headers: {
            "Content-Type": "application/json",
            "Content-Length": Buffer.byteLength(postData)
          }
        };

        const req = https.request(options, (res) => {
          let data = "";
          
          res.on("data", (chunk) => {
            data += chunk;
          });
          
          res.on("end", () => {
            if (res.statusCode && res.statusCode >= 200 && res.statusCode < 300) {
              resolve({ ok: true, data });
            } else {
              resolve({ ok: false, error: `HTTP ${res.statusCode}` });
            }
          });
        });

        req.on("error", (error) => {
          resolve({ ok: false, error: error.message });
        });

        req.write(postData);
        req.end();
      });
    }
  );
};
